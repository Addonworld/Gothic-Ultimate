#include "aibridge.h"

#include <Tempest/Log>
#include <Tempest/TextCodec>

#include "utils/fileutil.h"

#include <chrono>

#if defined(_WIN32)
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#pragma comment(lib,"ws2_32.lib")
#endif

using namespace Tempest;

// each running game has it's own companion
static uint16_t companionPort() {
#if defined(_WIN32)
  return uint16_t(47400+GetCurrentProcessId()%8000);
#else
  return 47400;
#endif
  }

static std::string toLine(const std::vector<std::string>& fields) {
  std::string ret;
  for(size_t i=0; i<fields.size(); ++i) {
    if(i>0)
      ret.push_back('\t');
    for(char c:fields[i])
      ret.push_back(c=='\t' || c=='\n' || c=='\r' ? ' ' : c);
    }
  ret.push_back('\n');
  return ret;
  }

static std::vector<std::string> split(std::string_view line) {
  std::vector<std::string> ret;
  while(true) {
    const auto tab = line.find('\t');
    ret.emplace_back(line.substr(0,tab));
    if(tab==std::string_view::npos)
      return ret;
    line = line.substr(tab+1);
    }
  }

AiBridge::AiBridge() {
  }

AiBridge::~AiBridge() {
  exitFlg = true;
  if(worker.joinable())
    worker.join();
#if defined(_WIN32)
  if(process!=nullptr)
    CloseHandle(HANDLE(process));
#endif
  }

void AiBridge::setHello(std::vector<std::string> fields) {
  std::lock_guard<std::mutex> guard(sync);
  hello = toLine(fields);
  }

void AiBridge::send(const std::vector<std::string>& fields) {
  if(!isStarted())
    return;
  std::lock_guard<std::mutex> guard(sync);
  outBuf += toLine(fields);
  }

auto AiBridge::receive() -> std::vector<std::vector<std::string>> {
  std::lock_guard<std::mutex> guard(sync);
  return std::exchange(in,{});
  }

#if defined(_WIN32)
bool AiBridge::start() {
  if(isStarted())
    return true;
  wchar_t path[MAX_PATH] = {};
  if(GetModuleFileNameW(nullptr,path,MAX_PATH)==0)
    return false;
  exe.assign(reinterpret_cast<const char16_t*>(path));
  exe = exe.substr(0,exe.find_last_of(u"\\/")+1) + u"ai\\SagaMost.exe";
  if(!FileUtil::exists(exe))
    return false;
  worker = std::thread([this](){ run(); });
  return true;
  }

bool AiBridge::runCompanion() {
  if(process!=nullptr) {
    if(WaitForSingleObject(HANDLE(process),0)==WAIT_TIMEOUT)
      return true;
    CloseHandle(HANDLE(process));
    process = nullptr;
    }
  std::wstring cmd = L"\"" + std::wstring(reinterpret_cast<const wchar_t*>(exe.c_str())) + L"\" " + std::to_wstring(GetCurrentProcessId()) + L" " + std::to_wstring(companionPort());
  std::wstring dir = cmd.substr(1,cmd.find_last_of(L'\\')-1);

  STARTUPINFOW        si = {};
  PROCESS_INFORMATION pi = {};
  si.cb = sizeof(si);
  if(!CreateProcessW(nullptr,cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,dir.c_str(),&si,&pi)) {
    Log::e("[ai] unable to start companion");
    return false;
    }
  CloseHandle(pi.hThread);
  process = pi.hProcess;
  return true;
  }

bool AiBridge::flush(uintptr_t sock) {
  std::string buf;
  {
  std::lock_guard<std::mutex> guard(sync);
  buf.swap(outBuf);
  }
  for(size_t at=0; at<buf.size();) {
    const int n = ::send(SOCKET(sock),buf.data()+at,int(buf.size()-at),0);
    if(n<=0)
      return false;
    at += size_t(n);
    }
  return true;
  }

void AiBridge::run() {
  WSADATA wsa = {};
  if(WSAStartup(MAKEWORD(2,2),&wsa)!=0)
    return;

  int failures = 0;
  while(!exitFlg && failures<5) {
    if(!runCompanion())
      break;

    SOCKET      s    = ::socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(companionPort());
    inet_pton(AF_INET,"127.0.0.1",&addr.sin_addr);
    if(::connect(s,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))!=0) {
      closesocket(s);
      std::this_thread::sleep_for(std::chrono::milliseconds(300));
      // companion may quit by itself
      if(WaitForSingleObject(HANDLE(process),0)!=WAIT_TIMEOUT)
        ++failures;
      continue;
      }
    BOOL noDelay = TRUE;
    setsockopt(s,IPPROTO_TCP,TCP_NODELAY,reinterpret_cast<const char*>(&noDelay),sizeof(noDelay));
    {
    std::lock_guard<std::mutex> guard(sync);
    outBuf = hello + outBuf;
    }

    std::string buf;
    while(!exitFlg && flush(s)) {
      fd_set rd = {};
      FD_ZERO(&rd);
      FD_SET(s,&rd);
      timeval tv = {0,15000};
      if(::select(0,&rd,nullptr,nullptr,&tv)<=0)
        continue;
      char tmp[4096];
      const int n = ::recv(s,tmp,sizeof(tmp),0);
      if(n<=0)
        break;
      buf.append(tmp,size_t(n));
      for(size_t e=buf.find('\n'); e!=std::string::npos; e=buf.find('\n')) {
        std::lock_guard<std::mutex> guard(sync);
        in.emplace_back(split(std::string_view(buf).substr(0,e)));
        buf.erase(0,e+1);
        }
      }
    closesocket(s);
    if(!exitFlg)
      ++failures;
    }
  WSACleanup();
  }
#else
bool AiBridge::start()              { return false; }
bool AiBridge::runCompanion()       { return false; }
bool AiBridge::flush(uintptr_t)     { return false; }
void AiBridge::run()                {}
#endif
