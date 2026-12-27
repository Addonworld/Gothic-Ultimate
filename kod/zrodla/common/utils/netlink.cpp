#include "netlink.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#include <algorithm>
#include <chrono>
#include <cstring>

#ifdef _WIN32

static const size_t   MaxFrame     = 1024*1024;
static const size_t   MaxFrameNew  = 1024;          // before peer has introduced itself
static const size_t   MaxOut       = 8*1024*1024;
static const size_t   MaxPeers     = 16;
static const uint64_t PingEvery    = 2000;
static const uint64_t Timeout      = 20000;
static const uint64_t TimeoutNew   = 8000;

static uint64_t nowMs() {
  using namespace std::chrono;
  return uint64_t(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
  }

struct NetLink::Impl final {
  struct Peer final {
    SOCKET               s        = INVALID_SOCKET;
    uint32_t             id       = 0;
    bool                 trusted  = false;
    bool                 kick     = false;
    uint64_t             since    = 0;
    uint64_t             lastIn   = 0;
    uint64_t             lastOut  = 0;
    std::vector<uint8_t> in, out;
    };

  std::mutex         sync;
  std::vector<Peer>  peers;
  std::vector<Event> events;
  std::atomic_bool   stop{false};
  std::thread        th;
  SOCKET             listener = INVALID_SOCKET;
  uint32_t           nextId   = 1;
  bool               wsa      = false;

  Impl() {
    WSADATA d = {};
    wsa = WSAStartup(MAKEWORD(2,2),&d)==0;
    }

  ~Impl() {
    halt();
    if(wsa)
      WSACleanup();
    }

  void halt() {
    stop = true;
    if(th.joinable())
      th.join();
    for(auto& p:peers)
      closesocket(p.s);
    peers.clear();
    events.clear();
    if(listener!=INVALID_SOCKET)
      closesocket(listener);
    listener = INVALID_SOCKET;
    stop     = false;
    }

  static void setup(SOCKET s) {
    u_long nb = 1;
    ioctlsocket(s,FIONBIO,&nb);
    BOOL   nd = TRUE;
    setsockopt(s,IPPROTO_TCP,TCP_NODELAY,reinterpret_cast<const char*>(&nd),sizeof(nd));
    }

  void add(SOCKET s, uint32_t id) {
    Peer p;
    p.s      = s;
    p.id     = id;
    p.since  = nowMs();
    p.lastIn = p.since;
    peers.push_back(std::move(p));
    Event e;
    e.type = Type::Opened;
    e.peer = id;
    events.push_back(std::move(e));
    }

  static void frame(std::vector<uint8_t>& out, const uint8_t* d, size_t size) {
    const uint32_t len = uint32_t(size);
    const auto*    l   = reinterpret_cast<const uint8_t*>(&len);
    out.insert(out.end(),l,l+4);
    out.insert(out.end(),d,d+size);
    }

  // returns reason of closing
  const char* readFrom(Peer& p, uint64_t now) {
    char buf[16*1024];
    for(int i=0; i<16; ++i) {
      const int n = recv(p.s,buf,int(sizeof(buf)),0);
      if(n==0)
        return "closed";
      if(n<0)
        return WSAGetLastError()==WSAEWOULDBLOCK ? nullptr : "connection lost";
      p.lastIn = now;
      p.in.insert(p.in.end(),buf,buf+n);

      size_t at = 0;
      while(p.in.size()-at>=4) {
        uint32_t len = 0;
        std::memcpy(&len,p.in.data()+at,4);
        if(len>(p.trusted ? MaxFrame : MaxFrameNew))
          return "bad data";
        if(p.in.size()-at-4<len)
          break;
        if(len>0) {
          Event e;
          e.type = Type::Data;
          e.peer = p.id;
          e.data.assign(p.in.begin()+std::ptrdiff_t(at+4),p.in.begin()+std::ptrdiff_t(at+4+len));
          events.push_back(std::move(e));
          }
        at += 4+len;
        }
      p.in.erase(p.in.begin(),p.in.begin()+std::ptrdiff_t(at));
      if(!p.trusted && p.in.size()>MaxFrameNew+4)
        return "bad data";
      }
    return nullptr;
    }

  const char* writeTo(Peer& p, uint64_t now) {
    size_t at = 0;
    while(at<p.out.size()) {
      const int n = ::send(p.s,reinterpret_cast<const char*>(p.out.data()+at),int(std::min<size_t>(p.out.size()-at,64*1024)),0);
      if(n<=0) {
        if(WSAGetLastError()==WSAEWOULDBLOCK)
          break;
        return "connection lost";
        }
      at       += size_t(n);
      p.lastOut = now;
      }
    p.out.erase(p.out.begin(),p.out.begin()+std::ptrdiff_t(at));
    return nullptr;
    }

  void loop() {
    while(!stop) {
      fd_set rd, wr;
      FD_ZERO(&rd);
      FD_ZERO(&wr);
      bool any = false;
      if(listener!=INVALID_SOCKET) {
        FD_SET(listener,&rd);
        any = true;
        }
      {
      std::lock_guard<std::mutex> g(sync);
      for(auto& p:peers) {
        FD_SET(p.s,&rd);
        if(!p.out.empty())
          FD_SET(p.s,&wr);
        any = true;
        }
      }
      if(!any) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        continue;
        }
      timeval tv = {0,4000};
      const int ready = select(0,&rd,&wr,nullptr,&tv);
      if(ready==SOCKET_ERROR)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));

      std::lock_guard<std::mutex> g(sync);
      const uint64_t now = nowMs();
      if(ready>0 && listener!=INVALID_SOCKET && FD_ISSET(listener,&rd)) {
        SOCKET s = accept(listener,nullptr,nullptr);
        if(s!=INVALID_SOCKET) {
          if(peers.size()>=MaxPeers) {
            closesocket(s);
            } else {
            setup(s);
            add(s,nextId++);
            }
          }
        }
      for(size_t i=0; i<peers.size(); ) {
        auto&       p   = peers[i];
        const char* err = nullptr;
        if(ready>0 && FD_ISSET(p.s,&rd))
          err = readFrom(p,now);
        if(err==nullptr && now-p.lastOut>PingEvery && p.out.empty())
          frame(p.out,nullptr,0);
        if(err==nullptr)
          err = writeTo(p,now);
        if(err==nullptr && p.out.size()>MaxOut)
          err = "too slow";
        if(err==nullptr && p.kick && (p.out.empty() || now-p.lastIn>Timeout))
          err = "removed";
        if(err==nullptr && now-p.lastIn>Timeout)
          err = "timeout";
        if(err==nullptr && !p.trusted && now-p.since>TimeoutNew)
          err = "timeout";
        if(err!=nullptr) {
          shutdown(p.s,SD_BOTH);
          closesocket(p.s);
          Event e;
          e.type = Type::Closed;
          e.peer = p.id;
          e.text = err;
          events.push_back(std::move(e));
          peers.erase(peers.begin()+std::ptrdiff_t(i));
          continue;
          }
        ++i;
        }
      }
    }

  void fail(const char* why) {
    std::lock_guard<std::mutex> g(sync);
    Event e;
    e.type = Type::Closed;
    e.peer = 1;
    e.text = why;
    events.push_back(std::move(e));
    }

  void dial(const std::string& address, uint16_t port) {
    addrinfo hint = {}, *list = nullptr;
    hint.ai_family   = AF_INET;
    hint.ai_socktype = SOCK_STREAM;
    hint.ai_protocol = IPPROTO_TCP;
    if(getaddrinfo(address.c_str(),std::to_string(port).c_str(),&hint,&list)!=0 || list==nullptr) {
      fail("unknown address");
      return;
      }
    SOCKET s = socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(s==INVALID_SOCKET) {
      freeaddrinfo(list);
      fail("no socket");
      return;
      }
    setup(s);
    ::connect(s,list->ai_addr,int(list->ai_addrlen));
    freeaddrinfo(list);
    for(int i=0; i<50 && !stop; ++i) {
      fd_set wr, ex;
      FD_ZERO(&wr);
      FD_ZERO(&ex);
      FD_SET(s,&wr);
      FD_SET(s,&ex);
      timeval tv = {0,100000};
      const int r = select(0,nullptr,&wr,&ex,&tv);
      if(r>0 && FD_ISSET(s,&wr)) {
        {
        std::lock_guard<std::mutex> g(sync);
        add(s,1);
        peers.back().trusted = true;
        }
        loop();
        return;
        }
      if(r<0 || (r>0 && FD_ISSET(s,&ex)))
        break;
      }
    closesocket(s);
    fail("no answer");
    }
  };

NetLink::NetLink():impl(new Impl()) {
  }

NetLink::~NetLink() {
  }

bool NetLink::host(uint16_t port, std::string& err) {
  impl->halt();
  SOCKET s = socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
  if(s==INVALID_SOCKET) {
    err = "no socket";
    return false;
    }
  BOOL ex = TRUE;
  setsockopt(s,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,reinterpret_cast<const char*>(&ex),sizeof(ex));
  sockaddr_in a = {};
  a.sin_family      = AF_INET;
  a.sin_port        = htons(port);
  a.sin_addr.s_addr = htonl(INADDR_ANY);
  if(bind(s,reinterpret_cast<const sockaddr*>(&a),sizeof(a))!=0 || listen(s,8)!=0) {
    err = "port is in use";
    closesocket(s);
    return false;
    }
  u_long nb = 1;
  ioctlsocket(s,FIONBIO,&nb);
  impl->listener = s;
  impl->th       = std::thread([this](){ impl->loop(); });
  return true;
  }

void NetLink::connect(std::string address, uint16_t port) {
  impl->halt();
  impl->th = std::thread([this,address=std::move(address),port](){ impl->dial(address,port); });
  }

void NetLink::close() {
  impl->halt();
  }

void NetLink::send(uint32_t peer, const std::vector<uint8_t>& msg) {
  std::lock_guard<std::mutex> g(impl->sync);
  for(auto& p:impl->peers)
    if(p.id==peer && !p.kick)
      Impl::frame(p.out,msg.data(),msg.size());
  }

void NetLink::kick(uint32_t peer) {
  std::lock_guard<std::mutex> g(impl->sync);
  for(auto& p:impl->peers)
    if(p.id==peer)
      p.kick = true;
  }

void NetLink::trust(uint32_t peer) {
  std::lock_guard<std::mutex> g(impl->sync);
  for(auto& p:impl->peers)
    if(p.id==peer)
      p.trusted = true;
  }

auto NetLink::poll() -> std::vector<Event> {
  std::lock_guard<std::mutex> g(impl->sync);
  std::vector<Event> ret;
  ret.swap(impl->events);
  return ret;
  }

#else

struct NetLink::Impl final {};
NetLink::NetLink():impl(new Impl()) {}
NetLink::~NetLink() {}
bool NetLink::host(uint16_t, std::string& err) { err = "not supported"; return false; }
void NetLink::connect(std::string, uint16_t) {}
void NetLink::close() {}
void NetLink::send(uint32_t, const std::vector<uint8_t>&) {}
void NetLink::kick(uint32_t) {}
void NetLink::trust(uint32_t) {}
auto NetLink::poll() -> std::vector<Event> { return {}; }

#endif
