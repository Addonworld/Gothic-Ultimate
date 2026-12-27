#include "herolook.h"

#include <algorithm>
#include <string>

#include "world/objects/npc.h"
#include "gothic.h"
#include "resources.h"

namespace {

struct Range { uint8_t from, to; };

// faces of part 2: scripts name them by the color of skin; 61 has no name, 162 is a zombie
const std::vector<Range> menFaces[4] = {
  {{19,19},{39,39},{41,57},{160,160}},
  {{0,3},{5,7},{9,10},{13,14},{16,16},{18,18},{20,27},{31,38},{58,60},{62,119},{159,159},{161,161}},
  {{8,8},{15,15},{29,30},{40,40},{120,128}},
  {{4,4},{11,12},{17,17},{28,28},{129,136}},
  };
const std::vector<Range> womenFaces[4] = {
  {{151,151}},
  {{137,140},{143,150},{152,156}},
  {{141,141},{158,158}},
  {{142,142},{157,157}},
  };

const char* menHeads[]   = {"HUM_HEAD_PONY","HUM_HEAD_THIEF","HUM_HEAD_FIGHTER","HUM_HEAD_PSIONIC","HUM_HEAD_BALD","HUM_HEAD_FATBALD"};
const char* womenHeads[] = {"HUM_HEAD_BABE","HUM_HEAD_BABE1","HUM_HEAD_BABE2","HUM_HEAD_BABE3","HUM_HEAD_BABE4",
                            "HUM_HEAD_BABE5","HUM_HEAD_BABE6","HUM_HEAD_BABE7","HUM_HEAD_BABE8"};
const char* dresses[]    = {"ARMOR_BAUBABE_L","ARMOR_BAUBABE_M","ARMOR_VLKBABE_L","ARMOR_VLKBABE_M","ARMOR_VLKBABE_H","ARMOR_DJG_BABE"};
const char* walkMds[]    = {"","HUMANS_RELAXED.MDS","HUMANS_ARROGANCE.MDS","HUMANS_MILITIA.MDS","HUMANS_MAGE.MDS",
                            "HUMANS_TIRED.MDS","HUMANS_DRUNKEN.MDS","HUMANS_BABE.MDS"};

// meshes and textures of part 2 have '2' in place of the first letter, when they are used in part 1
std::string ofPart2(const char* name) {
  std::string s = name;
  if(Gothic::inst().version().game==1)
    s[0] = '2';
  return s;
  }

}

std::vector<uint8_t> HeroLook::faces(bool female, uint8_t skin) {
  std::vector<uint8_t> ret;
  for(auto& r:(female ? womenFaces : menFaces)[std::min<uint8_t>(skin,3)])
    for(int i=r.from; i<=r.to; ++i)
      ret.push_back(uint8_t(i));
  return ret;
  }

const std::vector<const char*>& HeroLook::heads(bool female) {
  static const std::vector<const char*> m = {"Z kucykiem","Krótkie włosy","Wojownik","Nowicjusz","Łysa","Łysa, szeroka"};
  static const std::vector<const char*> w = {"Fryzura 1","Fryzura 2","Fryzura 3","Fryzura 4","Fryzura 5",
                                             "Fryzura 6","Fryzura 7","Fryzura 8","Fryzura 9"};
  return female ? w : m;
  }

std::vector<const char*> HeroLook::bodies(bool female, uint8_t skin) {
  if(female)
    return {"Suknia chłopki","Fartuch chłopki","Suknia mieszczki","Jasna suknia mieszczki","Strojna suknia","Strój myśliwej"};
  if(skin==1)
    return {"Zwykłe","Bohatera","Z tatuażami"};
  return {"Zwykłe"};
  }

const std::vector<const char*>& HeroLook::walks() {
  static const std::vector<const char*> w = {"Zwykły","Swobodny","Wyniosły","Wojskowy","Dostojny","Zmęczony","Pijany","Kobiecy"};
  return w;
  }

bool HeroLook::hasWalk(uint8_t w) {
  return w==0 || (w<std::size(walkMds) && Resources::loadSkeleton(walkMds[w])!=nullptr);
  }

void HeroLook::clean() {
  asked  = asked !=0;
  custom = custom!=0;
  female = female!=0;
  skin   = std::min<uint8_t>(skin,3);
  fat    = std::min<uint8_t>(fat,4);
  height = std::min<uint8_t>(height,4);
  if(head>=heads(female!=0).size())
    head = 0;
  if(body>=bodies(female!=0,skin).size())
    body = 0;
  if(walk>=std::size(walkMds))
    walk = 0;
  const auto f = faces(female!=0,skin);
  if(std::find(f.begin(),f.end(),face)==f.end())
    face = f[0];
  }

void HeroLook::apply(Npc& npc) const {
  if(!custom || npc.isMonster())
    return;
  static const float fatness[] = {-1.f,-0.5f,0.f,1.f,2.f};
  static const float size[]    = {0.94f,0.97f,1.f,1.03f,1.06f};

  npc.setLook(skin,female!=0);
  npc.setFatness(fatness[fat]);
  npc.setScale(size[height],size[height],size[height]);
  if(female) {
    npc.setVisualBody(face,0,4+skin,0,dresses[body],ofPart2(womenHeads[head]));
    } else {
    const int32_t tex = body==1 ? 8 : (body==2 ? 10 : skin);
    npc.setVisualBody(face,0,tex,0,ofPart2("HUM_BODY_NAKED0"),ofPart2(menHeads[head]));
    }
  }

void HeroLook::applyWalk(Npc& npc) const {
  if(npc.isMonster())
    return;
  for(size_t i=1; i<std::size(walkMds); ++i)
    if(hasWalk(uint8_t(i)))
      npc.delOverlay(Resources::loadSkeleton(walkMds[i]));
  if(walk!=0 && hasWalk(walk))
    npc.addOverlay(Resources::loadSkeleton(walkMds[walk]),0);
  }

std::string_view HeroLook::armorFor(bool female, std::string_view asc) {
  static const std::pair<std::string_view,std::string_view> list[] = {
    {"ARMOR_BAU_L","ARMOR_BAUBABE_L.ASC"}, {"ARMOR_BAU_M","ARMOR_BAUBABE_M.ASC"},
    {"ARMOR_VLK_L","ARMOR_VLKBABE_L.ASC"}, {"ARMOR_VLK_M","ARMOR_VLKBABE_M.ASC"}, {"ARMOR_VLK_H","ARMOR_VLKBABE_H.ASC"},
    {"ARMOR_DJG_L","ARMOR_DJG_BABE.ASC"},
    };
  if(female) {
    std::string up(asc.substr(0,asc.find('.')));
    for(auto& c:up)
      c = char(std::toupper(uint8_t(c)));
    for(auto& [m,w]:list)
      if(up==m)
        return w;
    }
  return asc;
  }
