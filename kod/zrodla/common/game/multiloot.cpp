#include "multiloot.h"

#include <array>
#include <bit>

#include <Tempest/Log>

#include <fstream>
#include <random>
#include <sstream>

#include "game/serialize.h"

using namespace Tempest;

void MultiHero::load(Serialize& fin) {
  int32_t  version = 0;
  uint32_t count   = 0;
  fin.read(version,id,count);
  applied.clear();
  debt.clear();
  for(uint32_t i=0; i<count; ++i) {
    uint64_t v = 0;
    fin.read(v);
    applied.insert(v);
    }
  fin.read(count);
  for(uint32_t i=0; i<count; ++i) {
    std::string name;
    uint64_t    v = 0;
    fin.read(name,v);
    debt[name] = v;
    }
  look = HeroLook();
  if(version>=2) {
    std::array<uint8_t,HeroLook::Size> b = {};
    for(auto& i:b)
      fin.read(i);
    look = std::bit_cast<HeroLook>(b);
    look.clean();
    }
  }

void MultiHero::save(Serialize& fout) const {
  const int32_t version = 2;
  fout.write(version,id,uint32_t(applied.size()));
  for(auto i:applied)
    fout.write(i);
  fout.write(uint32_t(debt.size()));
  for(auto& [name,v]:debt)
    fout.write(name,v);
  for(auto i:std::bit_cast<std::array<uint8_t,HeroLook::Size>>(look))
    fout.write(i);
  }

uint64_t MultiLoot::random() {
  std::random_device rd;
  uint64_t           v = 0;
  while(v==0)
    v = (uint64_t(rd())<<32) | uint64_t(rd());
  return v;
  }

static std::string oneWord(std::string s) {
  for(auto& c:s)
    if(uint8_t(c)<=' ')
      c = '_';
  return s.empty() ? "_" : s;
  }

void MultiLoot::load(std::string f) {
  file = std::move(f);
  list.clear();
  ids.clear();
  std::ifstream in(file);
  std::string   line;
  while(std::getline(in,line)) {
    std::istringstream s(line);
    MultiRobbery       r;
    size_t             count = 0;
    r.trade = false;
    s >> std::hex >> r.id >> r.victim >> r.robber >> std::dec >> r.time >> r.part >> r.victimNick >> r.robberNick >> count;
    for(size_t i=0; i<count && s; ++i) {
      MultiRobbery::Item it;
      s >> it.first >> it.second;
      r.items.push_back(std::move(it));
      }
    r.trade = (r.part&MultiRobbery::Trade)!=0;
    r.part &= ~MultiRobbery::Trade;
    if(!s || r.id==0) {
      if(!line.empty())
        Log::e("[multi] damaged line in ",file);
      continue;
      }
    if(ids.insert(r.id).second)
      list.push_back(std::move(r));
    }
  Log::i("[multi] robberies: ",list.size());
  }

bool MultiLoot::add(const MultiRobbery& r) {
  if(r.id==0 || !ids.insert(r.id).second)
    return false;
  list.push_back(r);
  std::ofstream out(file,std::ios::app);
  out << std::hex << r.id << ' ' << r.victim << ' ' << r.robber << std::dec << ' ' << r.time << ' ' << (r.part | (r.trade ? MultiRobbery::Trade : 0))
      << ' ' << oneWord(r.victimNick) << ' ' << oneWord(r.robberNick) << ' ' << r.items.size();
  for(auto& i:r.items)
    out << ' ' << oneWord(i.first) << ' ' << i.second;
  out << '\n';
  out.flush();
  if(!out.good())
    Log::e("[multi] unable to write ",file);
  return true;
  }
