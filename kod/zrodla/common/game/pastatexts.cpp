#include "pastatexts.h"

#include <Tempest/Application>
#include <Tempest/Dir>
#include <Tempest/File>
#include <Tempest/Log>
#include <Tempest/TextCodec>

#include <algorithm>
#include <cstring>
#include <stdexcept>

#include "utils/fileutil.h"
#include "commandline.h"
#include "gothic.h"
#include "game/fabula.h"
#include "game/watki.h"

using namespace Tempest;

static std::string toKey(std::string_view id) {
  std::string key(id);
  for(auto& c:key)
    if('a'<=c && c<='z')
      c = char(c-'a'+'A');
  return key;
  }

static const std::pair<char16_t,uint8_t> table[] = {
    {0x0105,0xB9},{0x0107,0xE6},{0x0119,0xEA},{0x0142,0xB3},{0x0144,0xF1},{0x00F3,0xF3},{0x015B,0x9C},{0x017A,0x9F},{0x017C,0xBF},
    {0x0104,0xA5},{0x0106,0xC6},{0x0118,0xCA},{0x0141,0xA3},{0x0143,0xD1},{0x00D3,0xD3},{0x015A,0x8C},{0x0179,0x8F},{0x017B,0xAF},
    {0x00DF,0xDF},
    };

std::string PastaTexts::toUtf8(std::string_view cp1250) {
  std::u16string ret;
  for(char ch:cp1250) {
    const auto c = uint8_t(ch);
    if(c<0x80) {
      ret.push_back(char16_t(c));
      continue;
      }
    auto it = std::find_if(std::begin(table),std::end(table),[c](const auto& i) { return i.second==c; });
    if(it!=std::end(table))
      ret.push_back(it->first);
    }
  return TextCodec::toUtf8(ret);
  }

std::string PastaTexts::toCp1250(std::string_view utf8) {
  std::string ret;
  for(auto c:TextCodec::toUtf16(std::string(utf8))) {
    if(c<0x80) {
      ret.push_back(char(c));
      continue;
      }
    if(c==0x2026) {
      ret += "...";
      continue;
      }
    if(c==0x2013 || c==0x2014) {
      ret.push_back('-');
      continue;
      }
    if(c==0x201E || c==0x201D || c==0x201C) {
      ret.push_back('"');
      continue;
      }
    auto it = std::find_if(std::begin(table),std::end(table),[c](const auto& i) { return i.first==c; });
    if(it!=std::end(table))
      ret.push_back(char(it->second));
    }
  return ret;
  }

std::atomic_bool PastaTexts::chapterZero = {false};

PastaTexts::PastaTexts() {
  if(!CommandLine::inst().isSaga())
    return;
  const auto time   = Application::tickCount();
  const bool part2  = Gothic::inst().sagaPart()==2;
  const bool rewrit = Gothic::settingsGetI("SAGA","oryginalneTeksty")==0 && Fabula::isPastaStory();

  // rewritten dialogs of the game itself: part 1 and people of the colony in part 2
  if(rewrit)
    loadSet(std::u16string(CommandLine::inst().rootPath())+u"pasty/");
  if(rewrit && part2) {
    // townspeople, all chapters
    loadSet(std::u16string(CommandLine::inst().rootPath())+u"pasty_mieszkancy/");
    std::swap(lines, lines0);
    std::swap(voices,voices0);
    loadSet(std::u16string(CommandLine::inst().rootPath())+u"pasty_rozdzial0/");
    std::swap(lines, lines0);
    std::swap(voices,voices0);
    Log::i("[pasty] chapter 0: lines ",lines0.size(),", voices ",voices0.size());
    }
  // lines of the additional story
  if(part2) {
    const auto root = Fabula::storyPath();
    loadSet(root);
    if(FileUtil::exists(root+u"watki.txt"))
      loadStories(root+u"watki.txt");
    }
  if(lines.empty())
    return;
  makeDecks();
  Log::i("[pasty] lines: ",lines.size(),", with versions: ",decks.size(),", time: ",Application::tickCount()-time," ms");
  }

void PastaTexts::loadSet(const std::u16string& root) {
  const auto dir = root + u"kwestie/";
  if(!FileUtil::exists(dir))
    return;

  Dir::scan(dir,[&](const std::u16string& name, Dir::FileType type) {
    if(type==Dir::FT_File && name.size()>4 && name.substr(name.size()-4)==u".txt")
      loadFile(dir+name);
    });
  if(FileUtil::exists(root+u"napisy.txt"))
    loadFile(root+u"napisy.txt");
  loadPack(root+u"glosy.pak");

  // separate recordings are newer than ones from the pack
  const auto glosy = root + u"glosy/";
  if(FileUtil::exists(glosy))
    Dir::scan(glosy,[&](const std::u16string& name, Dir::FileType type) {
      if(type==Dir::FT_File && name.size()>4 && name.substr(name.size()-4)==u".wav")
        voices[toKey(TextCodec::toUtf8(name.substr(0,name.size()-4)))] = Voice{glosy+name,0,0};
      });
  }

// recordings in one file: "GSPAK1\n\0", count, then (length of name, name, offset, size), then content
void PastaTexts::loadPack(const std::u16string& path) {
  if(!FileUtil::exists(path))
    return;
  try {
    RFile    f(path);
    char     magic[8] = {};
    uint32_t head[2]  = {}; // count of files, size of index
    const uint64_t full = f.size();
    if(f.read(magic,8)!=8 || std::string_view(magic,7)!="GSPAK1\n" || f.read(head,8)!=8 || head[1]>full)
      throw std::runtime_error("bad header");
    std::vector<uint8_t> index(head[1]);
    if(f.read(index.data(),index.size())!=index.size())
      throw std::runtime_error("bad index");
    size_t at = 0;
    for(uint32_t i=0; i<head[0]; ++i) {
      if(at+1>index.size() || at+1+index[at]+8>index.size())
        throw std::runtime_error("bad entry");
      const size_t len = index[at];
      std::string  key(reinterpret_cast<const char*>(&index[at+1]),len);
      uint32_t     pos[2] = {};
      std::memcpy(pos,&index[at+1+len],8);
      at += 1+len+8;
      if(uint64_t(pos[0])+pos[1]>full || pos[1]==0)
        throw std::runtime_error("bad range");
      voices[toKey(key)] = Voice{path,pos[0],pos[1]};
      }
    }
  catch(const std::exception& e) {
    Log::e("[pasty] unable to read \"",TextCodec::toUtf8(path),"\": ",e.what());
    }
  catch(...) {
    Log::e("[pasty] unable to read \"",TextCodec::toUtf8(path),"\"");
    }
  }

static std::string deckKey(std::string_view id) {
  auto       key  = toKey(id);
  const auto talk = key.find("_SMALLTALK");
  if(key.compare(0,4,"SVM_")==0 && talk!=std::string::npos)
    key.resize(talk+10);
  return key.substr(0,key.find('#'));
  }

void PastaTexts::makeDecks() {
  for(auto& [id,text]:lines)
    if(hasVoice(id))
      decks[deckKey(id)].ids.push_back(id);
  std::erase_if(decks,[](const auto& d) { return d.second.ids.size()<2; });
  for(auto& [key,deck]:decks) {
    std::sort(deck.ids.begin(),deck.ids.end());
    std::shuffle(deck.ids.begin(),deck.ids.end(),rnd);
    }
  }

auto PastaTexts::findDeck(std::string_view id) const -> Deck* {
  if(decks.empty())
    return nullptr;
  auto it = decks.find(deckKey(id));
  return it!=decks.end() ? &it->second : nullptr;
  }

auto PastaTexts::variant(std::string_view id) const -> std::string {
  auto deck = findDeck(id);
  return deck!=nullptr ? deck->ids[deck->at] : std::string(id);
  }

void PastaTexts::spoken(std::string_view id) const {
  auto deck = findDeck(id);
  if(deck==nullptr)
    return;
  Log::d("[pasty] said ",deck->ids[deck->at]," for ",std::string(id));
  if(++deck->at<deck->ids.size())
    return;
  const auto last = deck->ids.back();
  std::shuffle(deck->ids.begin(),deck->ids.end(),rnd);
  if(deck->ids.front()==last)
    std::swap(deck->ids.front(),deck->ids.back());
  deck->at = 0;
  }

void PastaTexts::loadFile(const std::u16string& path) {
  std::string text;
  try {
    RFile f(path);
    text.resize(f.size());
    text.resize(f.read(text.data(),text.size()));
    }
  catch(...) {
    Log::e("[pasty] unable to read \"",TextCodec::toUtf8(path),"\"");
    return;
    }

  std::string_view src = text;
  if(src.substr(0,3)=="\xEF\xBB\xBF")
    src.remove_prefix(3);
  while(!src.empty()) {
    const auto end = src.find('\n');
    auto       ln  = src.substr(0,end);
    src = end==std::string_view::npos ? std::string_view() : src.substr(end+1);
    while(!ln.empty() && (ln.back()=='\r' || ln.back()==' '))
      ln.remove_suffix(1);

    const auto tab = ln.find('\t');
    if(ln.empty() || ln[0]=='#' || tab==std::string_view::npos || tab+1==ln.size())
      continue;
    lines[toKey(toCp1250(ln.substr(0,tab)))] = toCp1250(ln.substr(tab+1));
    }
  }

// lines of small stories
void PastaTexts::loadStories(const std::u16string& path) {
  using sv = std::string_view;
  std::unordered_map<std::string,std::string> voice;
  std::unordered_map<std::string,size_t>      count;
  Watki::parse(Watki::logicPath(),[&](sv id, sv key, sv val) {
    if(key=="glos")
      voice[std::string(id)] = std::string(val);
    });
  Watki::parse(path,[&](sv id, sv key, sv val) {
    if(key!="B" && key!="N")
      return;
    const std::string b(id);
    const auto        v = voice.find(b);
    lines[Watki::lineId(b,key=="B",v!=voice.end() ? v->second : "00",count[b]++)] = toCp1250(val);
    });
  }

bool PastaTexts::has(std::string_view id) const {
  return find(id)!=nullptr;
  }

auto PastaTexts::find(std::string_view id) const -> const std::string* {
  if(lines.empty() && lines0.empty())
    return nullptr;
  if(chapterZero)
    if(auto it = lines0.find(toKey(id)); it!=lines0.end())
      return &it->second;
  auto it = lines.find(toKey(id));
  return it!=lines.end() ? &it->second : nullptr;
  }

auto PastaTexts::findVoice(std::string_view id) const -> const Voice* {
  if(chapterZero && lines0.find(toKey(id))!=lines0.end()) {
    // voice of the usual line doesn't match
    auto it = voices0.find(toKey(toUtf8(id)));
    return it!=voices0.end() ? &it->second : nullptr;
    }
  auto it = voices.find(toKey(toUtf8(id)));
  return it!=voices.end() ? &it->second : nullptr;
  }

bool PastaTexts::hasVoice(std::string_view key) const {
  return findVoice(key)!=nullptr;
  }

bool PastaTexts::loadVoice(std::string_view id, std::vector<uint8_t>& bytes) const {
  const auto* v = findVoice(id);
  if(v==nullptr)
    return false;
  try {
    RFile f(v->path);
    bytes.resize(v->size>0 ? v->size : f.size());
    if(v->offset>0)
      f.seek(v->offset);
    return f.read(bytes.data(),bytes.size())==bytes.size();
    }
  catch(...) {
    return false;
    }
  }

uint32_t PastaTexts::readTime(std::string_view text) {
  return std::clamp(uint32_t(text.size()*65),1800u,16000u);
  }
