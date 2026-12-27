#include "saga.h"

#include <Tempest/File>
#include <Tempest/MemReader>
#include <Tempest/MemWriter>
#include <Tempest/Pixmap>
#include <Tempest/Log>
#include <Tempest/TextCodec>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <unordered_map>

#include "commandline.h"
#include "gothic.h"
#include "game/gamesession.h"
#include "game/gamescript.h"
#include "game/inventory.h"
#include "game/pastatexts.h"
#include "game/fabula.h"
#include "game/questlog.h"
#include "game/savegameheader.h"
#include "game/serialize.h"
#include "world/objects/interactive.h"
#include "world/objects/item.h"
#include "world/objects/npc.h"
#include "world/world.h"

using namespace Tempest;

static constexpr int TALENT_PICKPOCKET_G1 = 6;

struct TrophyMap { const char* g1; const char* g2[2]; };
static const TrophyMap sagaTrophy[8] = {
  {"KNOWS_GETTEETH",       {"TROPHY_TEETH",       nullptr}},
  {"KNOWS_GETCLAWS",       {"TROPHY_CLAWS",       nullptr}},
  {"KNOWS_GETFUR",         {"TROPHY_FUR",         nullptr}},
  {"KNOWS_GETHIDE",        {"TROPHY_REPTILESKIN", nullptr}},
  {"KNOWS_GETTONGUE",      {"TROPHY_FIRETONGUE",  nullptr}},
  {"KNOWS_GETMCMANDIBLES", {"TROPHY_MANDIBLES",   nullptr}},
  {"KNOWS_GETMCPLATES",    {"TROPHY_CRAWLERPLATE",nullptr}},
  {"KNOWS_GETBFSTING",     {"TROPHY_BFSTING",     "TROPHY_BFWING"}},
  };

// Hand-made equivalents. Whatever is not here: nearest weapon/armor by numbers, or gold.
static const std::unordered_map<std::string_view,std::string_view> sagaItems = {
  // money: ore stays ore; old coins are gold, see isOldCoin
  {"ITMINUGGET","ITMI_NUGGET"},
  // ammunition, tools
  {"ITAMARROW","ITRW_ARROW"}, {"ITAMBOLT","ITRW_BOLT"}, {"ITKELOCKPICK","ITKE_LOCKPICK"},
  {"ITLSTORCH","ITLSTORCH"}, {"ITLSTORCHBURNING","ITLSTORCHBURNING"}, {"ITLSTORCHBURNED","ITLSTORCHBURNED"}, {"ITLSTORCHFIRESPIT","ITLSTORCHFIRESPIT"},
  {"ITMWPICKAXE","ITMW_2H_AXE_L_01"},
  {"ITMISWORDRAW","ITMISWORDRAW"}, {"ITMISWORDRAWHOT","ITMISWORDRAWHOT"},
  {"ITMISWORDBLADEHOT","ITMISWORDBLADEHOT"}, {"ITMISWORDBLADE","ITMISWORDBLADE"},
  // armor
  {"VLK_ARMOR_L","ITAR_LEATHER_L"}, {"VLK_ARMOR_M","ITAR_LEATHER_L"}, {"SFB_ARMOR_L","ITAR_LEATHER_L"},
  {"STT_ARMOR_M","ITAR_LEATHER_L"}, {"STT_ARMOR_H","ITAR_DIEGO"},
  {"GRD_ARMOR_L","ITAR_DIEGO"}, {"GRD_ARMOR_M","ITAR_BLOODWYN_ADDON"}, {"GRD_ARMOR_H","ITAR_BLOODWYN_ADDON"},
  {"GRD_ARMOR_I","ITAR_BLOODWYN_ADDON"},
  {"EBR_ARMOR_M","ITAR_OREBARON_ADDON"}, {"EBR_ARMOR_H","ITAR_OREBARON_ADDON"}, {"EBR_ARMOR_H2","ITAR_OREBARON_ADDON"},
  {"ORG_ARMOR_L","ITAR_LEATHER_L"}, {"ORG_ARMOR_M","ITAR_LEATHER_L"}, {"ORG_ARMOR_H","ITAR_SLD_L"},
  {"SLD_ARMOR_L","ITAR_SLD_L"}, {"SLD_ARMOR_M","ITAR_SLD_M"}, {"SLD_ARMOR_H","ITAR_SLD_H"},
  {"NOV_ARMOR_L","ITAR_LESTER"}, {"NOV_ARMOR_M","ITAR_LESTER"}, {"NOV_ARMOR_H","ITAR_LESTER"},
  {"TPL_ARMOR_L","ITAR_LESTER"}, {"TPL_ARMOR_M","ITAR_CORANGAR"}, {"TPL_ARMOR_H","ITAR_CORANGAR"},
  {"GUR_ARMOR_M","ITAR_LESTER"}, {"GUR_ARMOR_H","ITAR_LESTER"},
  {"KDF_ARMOR_L","ITAR_KDF_L"}, {"KDF_ARMOR_H","ITAR_KDF_H"},
  {"KDW_ARMOR_L","ITAR_KDW_L_ADDON"}, {"KDW_ARMOR_H","ITAR_KDW_H"},
  {"DMB_ARMOR_M","ITAR_XARDAS"}, {"CRW_ARMOR_H","ITAR_DJG_CRAWLER"},
  {"ORE_ARMOR_M","ITAR_RAVEN_ADDON"}, {"ORE_ARMOR_H","ITAR_RAVEN_ADDON"}, {"LAW_ARMOR","ITAR_JUDGE"},
  // amulets
  {"SCHUTZAMULETT_FEUER","ITAM_PROT_FIRE_01"}, {"SCHUTZAMULETT_WAFFEN","ITAM_PROT_EDGE_01"},
  {"SCHUTZAMULETT_GESCHOSSE","ITAM_PROT_POINT_01"}, {"SCHUTZAMULETT_MAGIE","ITAM_PROT_MAGE_01"},
  {"SCHUTZAMULETT_MAGIE_FEUER","ITAM_PROT_MAGE_01"}, {"SCHUTZAMULETT_WAFFEN_GESCHOSSE","ITAM_PROT_EDGE_01"},
  {"SCHUTZAMULETT_TOTAL","ITAM_PROT_TOTAL_01"},
  {"GEWANDTHEITSAMULETT","ITAM_DEX_01"}, {"GEWANDTHEITSAMULETT2","ITAM_DEX_01"},
  {"STAERKEAMULETT","ITAM_STRG_01"}, {"STAERKEAMULETT2","ITAM_STRG_01"},
  {"LEBENSAMULETT","ITAM_HP_01"}, {"AMULETT_DER_MAGIE","ITAM_MANA_01"},
  {"AMULETT_DER_MACHT","ITAM_DEX_STRG_01"}, {"AMULETT_DER_ERLEUCHTUNG","ITAM_HP_MANA_01"},
  // rings
  {"SCHUTZRING_FEUER1","ITRI_PROT_FIRE_01"}, {"SCHUTZRING_FEUER2","ITRI_PROT_FIRE_02"},
  {"SCHUTZRING_GESCHOSSE1","ITRI_PROT_POINT_01"}, {"SCHUTZRING_GESCHOSSE2","ITRI_PROT_POINT_02"},
  {"SCHUTZRING_WAFFEN1","ITRI_PROT_EDGE_01"}, {"SCHUTZRING_WAFFEN2","ITRI_PROT_EDGE_02"},
  {"SCHUTZRING_MAGIE1","ITRI_PROT_MAGE_01"}, {"SCHUTZRING_MAGIE2","ITRI_PROT_MAGE_02"},
  {"SCHUTZRING_MAGIE1_FIRE1","ITRI_PROT_MAGE_01"}, {"SCHUTZRING_MAGIE2_FIRE2","ITRI_PROT_MAGE_02"},
  {"SCHUTZRING_GESCHOSSE1_WAFFEN1","ITRI_PROT_EDGE_01"}, {"SCHUTZRING_GESCHOSSE2_WAFFEN2","ITRI_PROT_EDGE_02"},
  {"SCHUTZRING_TOTAL1","ITRI_PROT_TOTAL_01"}, {"SCHUTZRING_TOTAL2","ITRI_PROT_TOTAL_02"},
  {"RING_DES_GESCHICKS","ITRI_DEX_01"}, {"RING_DES_GESCHICKS2","ITRI_DEX_02"},
  {"RING_DES_LEBENS","ITRI_HP_01"}, {"RING_DES_LEBENS2","ITRI_HP_02"},
  {"STAERKERING","ITRI_STR_01"}, {"STAERKERING2","ITRI_STR_02"},
  {"RING_DER_MAGIE","ITRI_MANA_01"}, {"RING_DER_ERLEUCHTUNG","ITRI_HP_MANA_01"}, {"MACHTRING","ITRI_DEX_STRG_01"},
  // runes
  {"ITARRUNELIGHT","ITRU_LIGHT"}, {"ITARRUNEFIREBOLT","ITRU_FIREBOLT"}, {"ITARRUNEFIREBALL","ITRU_INSTANTFIREBALL"},
  {"ITARRUNEFIRESTORM","ITRU_FIRESTORM"}, {"ITARRUNEFIRERAIN","ITRU_FIRERAIN"}, {"ITARRUNETHUNDERBOLT","ITRU_ZAP"},
  {"ITARRUNETHUNDERBALL","ITRU_THUNDERBALL"}, {"ITARRUNECHAINLIGHTNING","ITRU_LIGHTNINGFLASH"},
  {"ITARRUNEICECUBE","ITRU_ICECUBE"}, {"ITARRUNEICEWAVE","ITRU_ICEWAVE"}, {"ITARRUNEHEAL","ITRU_LIGHTHEAL"},
  {"ITARRUNEWINDFIST","ITRU_WINDFIST"}, {"ITARRUNESTORMFIST","ITRU_WINDFIST"}, {"ITARRUNESLEEP","ITRU_SLEEP"},
  {"ITARRUNEPYROKINESIS","ITRU_PYROKINESIS"}, {"ITARRUNEDESTROYUNDEAD","ITRU_HARMUNDEAD"},
  {"ITARRUNEBREATHOFDEATH","ITRU_BREATHOFDEATH"}, {"URIZIELRUNE","ITRU_MASSDEATH"},
  // scrolls
  {"ITARSCROLLLIGHT","ITSC_LIGHT"}, {"ITARSCROLLFIREBOLT","ITSC_FIREBOLT"}, {"ITARSCROLLFIREBALL","ITSC_INSTANTFIREBALL"},
  {"ITARSCROLLFIRESTORM","ITSC_FIRESTORM"}, {"ITARSCROLLFIRERAIN","ITSC_FIRERAIN"}, {"ITARSCROLLTHUNDERBOLT","ITSC_ZAP"},
  {"ITARSCROLLTHUNDERBALL","ITSC_THUNDERBALL"}, {"ITARSCROLLCHAINLIGHTNING","ITSC_LIGHTNINGFLASH"},
  {"ITARSCROLLICECUBE","ITSC_ICECUBE"}, {"ITARSCROLLICEWAVE","ITSC_ICEWAVE"}, {"ITARSCROLLHEAL","ITSC_LIGHTHEAL"},
  {"ITARSCROLLWINDFIST","ITSC_WINDFIST"}, {"ITARSCROLLSTORMFIST","ITSC_WINDFIST"}, {"ITARSCROLLSLEEP","ITSC_SLEEP"},
  {"ITARSCROLLCHARM","ITSC_CHARM"}, {"ITARSCROLLFEAR","ITSC_FEAR"}, {"ITARSCROLLPYROKINESIS","ITSC_PYROKINESIS"},
  {"ITARSCROLLDESTROYUNDEAD","ITSC_HARMUNDEAD"}, {"ITARSCROLLSHRINK","ITSC_SHRINK"},
  {"ITARSCROLLARMYOFDARKNESS","ITSC_ARMYOFDARKNESS"}, {"ITARSCROLLSUMMONDEMON","ITSC_SUMDEMON"},
  {"ITARSCROLLSUMMONGOLEM","ITSC_SUMGOL"}, {"ITARSCROLLSUMMONSKELETONS","ITSC_SUMSKEL"},
  {"ITARSCROLLTRFLURKER","ITSC_TRFLURKER"}, {"ITARSCROLLTRFSCAVENGER","ITSC_TRFSCAVENGER"},
  {"ITARSCROLLTRFSHADOWBEAST","ITSC_TRFSHADOWBEAST"}, {"ITARSCROLLTRFSNAPPER","ITSC_TRFSNAPPER"},
  {"ITARSCROLLTRFWARAN","ITSC_TRFWARAN"}, {"ITARSCROLLTRFWOLF","ITSC_TRFWOLF"}, {"ITARSCROLLTRFORCDOG","ITSC_TRFWARG"},
  {"ITARSCROLLTRFMOLERAT","ITSC_TRFGIANTRAT"},
  // potions
  {"ITFO_POTION_HEALTH_01","ITPO_HEALTH_01"}, {"ITFO_POTION_HEALTH_02","ITPO_HEALTH_02"}, {"ITFO_POTION_HEALTH_03","ITPO_HEALTH_03"},
  {"ITFO_POTION_MANA_01","ITPO_MANA_01"}, {"ITFO_POTION_MANA_02","ITPO_MANA_02"}, {"ITFO_POTION_MANA_03","ITPO_MANA_03"},
  {"ITFO_POTION_HEALTH_PERMA_01","ITPO_PERM_HEALTH"}, {"ITFO_POTION_HEALTH_PERMA_02","ITPO_PERM_HEALTH"}, {"ITFO_POTION_HEALTH_PERMA_03","ITPO_PERM_HEALTH"},
  {"ITFO_POTION_MANA_PERMA_01","ITPO_PERM_MANA"}, {"ITFO_POTION_MANA_PERMA_02","ITPO_PERM_MANA"}, {"ITFO_POTION_MANA_PERMA_03","ITPO_PERM_MANA"},
  {"ITFO_POTION_STRENGTH_01","ITPO_PERM_STR"}, {"ITFO_POTION_STRENGTH_02","ITPO_PERM_STR"}, {"ITFO_POTION_STRENGTH_03","ITPO_PERM_STR"},
  {"ITFO_POTION_DEX_01","ITPO_PERM_DEX"}, {"ITFO_POTION_DEX_02","ITPO_PERM_DEX"}, {"ITFO_POTION_DEX_03","ITPO_PERM_DEX"},
  {"ITFO_POTION_HASTE_01","ITPO_SPEED"}, {"ITFO_POTION_HASTE_02","ITPO_SPEED"}, {"ITFO_POTION_HASTE_03","ITPO_SPEED"},
  {"ITFO_POTION_WATER_01","ITFO_WATER"},
  // food
  {"ITFOAPPLE","ITFO_APPLE"}, {"ITFOBEER","ITFO_BEER"}, {"ITFO_OM_BEER_01","ITFO_BEER"}, {"ITFOBOOZE","ITFO_BOOZE"},
  {"ITFOWINE","ITFO_WINE"}, {"ITFOCHEESE","ITFO_CHEESE"}, {"ITFOLOAF","ITFO_BREAD"}, {"ITFORICE","ITFO_BREAD"},
  {"ITFOSOUP","ITFO_STEW"}, {"ITFOMEATBUGRAGOUT","ITFO_STEW"}, {"ITFOCRAWLERSOUP","ITFO_STEW"},
  {"ITFOMUTTON","ITFOMUTTON"}, {"ITFO_MUTTON_01","ITFOMUTTON"}, {"ITFOMUTTONRAW","ITFOMUTTONRAW"},
  // plants
  {"ITFO_WINEBERRYS_01","ITPL_FORESTBERRY"}, {"ITFO_PLANTS_BERRYS_01","ITPL_PLANEBERRY"}, {"ITFO_PLANTS_FLAMEBERRY_01","ITPL_PLANEBERRY"},
  {"ITFO_PLANTS_HERB_01","ITPL_HEALTH_HERB_01"}, {"ITFO_PLANTS_HERB_02","ITPL_HEALTH_HERB_02"}, {"ITFO_PLANTS_HERB_03","ITPL_HEALTH_HERB_03"},
  {"ITFO_PLANTS_MUSHROOM_01","ITPL_MUSHROOM_01"}, {"ITFO_PLANTS_MUSHROOM_02","ITPL_MUSHROOM_02"},
  {"ITFO_PLANTS_SERAPHIS_01","ITPL_BLUEPLANT"}, {"ITFO_PLANTS_VELAYIS_01","ITPL_BLUEPLANT"},
  {"ITFO_PLANTS_STONEROOT_01","ITPL_MANA_HERB_01"}, {"ITFO_PLANTS_STONEROOT_02","ITPL_MANA_HERB_02"},
  {"ITMI_PLANTS_SWAMPHERB_01","ITPL_SWAMPHERB"},
  // joints
  {"ITMIJOINT_1","ITMI_JOINT"}, {"ITMIJOINT_2","ITMI_JOINT"}, {"ITMIJOINT_3","ITMI_JOINT"},
  {"SPECIALJOINT","ITMI_JOINT"}, {"RECRUITJOINT","ITMI_JOINT"},
  // misc
  {"ITMI_ALCHEMY_SULPHUR_01","ITMI_SULFUR"}, {"ITMI_STUFF_OLDCOIN_01","ITMI_OLDCOIN"}, {"ITMI_STUFF_OLDCOIN_02","ITMI_OLDCOIN"},
  {"ITMIFLASK","ITMI_FLASK"}, {"ITMIHAMMER","ITMI_HAMMER"}, {"ITMILUTE","ITMI_LUTE"}, {"ITMIBRUSH","ITMI_BRUSH"},
  {"ITMISCOOP","ITMI_SCOOP"}, {"ITMISTOMPER","ITMI_STOMPER"}, {"ITMI_STUFF_PAN_01","ITMI_PAN"},
  // trophies
  {"ITAT_TEETH_01","ITAT_TEETH"}, {"ITAT_CLAWS_01","ITAT_CLAW"}, {"ITAT_WOLF_01","ITAT_WOLFFUR"}, {"ITAT_WOLF_02","ITAT_WARGFUR"},
  {"ITAT_BLOODFLY_01","ITAT_WING"}, {"ITAT_BLOODFLY_02","ITAT_STING"}, {"ITAT_CRAWLER_01","ITAT_CRAWLERMANDIBLES"},
  {"ITAT_CRAWLER_02","ITAT_CRAWLERPLATE"}, {"ITAT_LURKER_01","ITAT_LURKERCLAW"}, {"ITAT_LURKER_02","ITAT_LURKERSKIN"},
  {"ITAT_SHADOW_01","ITAT_SHADOWFUR"}, {"ITAT_SHADOW_02","ITAT_SHADOWHORN"}, {"ITAT_SWAMPSHARK_01","ITAT_SHARKSKIN"},
  {"ITAT_SWAMPSHARK_02","ITAT_SHARKTEETH"}, {"ITAT_TROLL_01","ITAT_TROLLFUR"}, {"ITAT_TROLL_02","ITAT_TROLLTOOTH"},
  {"ITAT_MEATBUG_01","ITAT_MEATBUGFLESH"}, {"ITAT_WARAN_01","ITAT_WARANFIRETONGUE"},
  {"ITAT_STONEGOLEM_01","ITAT_STONEGOLEMHEART"}, {"ITAT_FIREGOLEM_01","ITAT_FIREGOLEMHEART"},
  {"ITAT_ICEGOLEM_01","ITAT_ICEGOLEMHEART"}, {"ITAT_ICEGOLEM_02","ITAT_ICEGOLEMHEART"},
  };

static std::string upper(std::string_view s) {
  std::string r(s);
  for(auto& c:r)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return r;
  }

// both games have it under the same name: since rules 2, before that hero had to leave it
static bool isSinceRules2(std::string_view sym) {
  return sym=="ITMISWORDRAWHOT" || sym=="ITMISWORDBLADE" || sym=="ITMISWORDBLADEHOT" || sym.starts_with("ITLSTORCHB") || sym=="ITLSTORCHFIRESPIT";
  }

// item of part 2 -> same item of part 1. Has to be called with scripts of part 2.
//  G1_X - thing of the colony; next are things, that are the same in both games (arrows, runes); all others have a copy G2_X in part 1
static std::string colonyItem(GameScript& script, const std::string& sym) {
  if(sym.starts_with("G1_"))
    return sym.substr(3);
  if(sym=="ITMI_NUGGET")
    return "ITMINUGGET";
  // several items may have one counterpart: those with own colony version don't count, and same name is better
  std::string ret;
  for(auto& [g1,g2]:sagaItems) {
    if(g2!=sym || script.findSymbolIndex("G1_"+std::string(g1))!=size_t(-1))
      continue;
    if(g1==g2)
      return std::string(g1);
    if(ret.empty() || g1<ret)
      ret = std::string(g1);
    }
  return ret.empty() ? "G2_"+sym : ret;
  }

// was this item of part 2 taken away from Khorinis by the hero? Rules: see GameSession::itemRules
static bool isTakenFromKhorinis(GameScript& script, const std::string& sym, const std::vector<std::string>& travels, int32_t rules) {
  if(colonyItem(script,sym).starts_with("G2_"))
    return rules>=2 && std::binary_search(travels.begin(),travels.end(),sym);
  return rules>=2 || !isSinceRules2(sym);
  }

// same for an item of part 1
static bool isTakenFromColony(const std::string& sym, const std::vector<std::string>& travels, int32_t rules) {
  if(sym.starts_with("G2_"))
    return true;
  if(!std::binary_search(travels.begin(),travels.end(),sym))
    return false;
  if(rules>=2)
    return true;
  // runes and scrolls, that work only in the colony, had no copy
  const bool magic = sym.starts_with("ITARRUNE") || sym.starts_with("ITARSCROLL");
  return !(magic && sagaItems.find(sym)==sagaItems.end()) && !sym.starts_with("ITLSTORCHB") && sym!="ITLSTORCHFIRESPIT";
  }

// old coins of the colony are money in Khorinis: one coin is one piece of gold.
// Only this way: gold must not come back as coins, traders of the colony would give ore for it
static bool isOldCoin(std::string_view sym) {
  return sym=="ITMI_STUFF_OLDCOIN_01" || sym=="ITMI_STUFF_OLDCOIN_02";
  }

static void unequipAll(Npc& pl) {
  std::vector<size_t> worn;
  for(auto it=pl.inventory().iterator(Inventory::T_Inventory); it.isValid(); ++it)
    if(it.isEquipped())
      worn.push_back(it->clsId());
  for(auto id:worn)
    for(int r=0; r<2; ++r) // two rings of same kind
      pl.unequipItem(id);
  }

// takes away things, that hero carries with him
template<class F>
static void dropItems(Npc& pl, zenkit::DaedalusVm& vm, F&& isTravelling) {
  std::unordered_map<size_t,size_t> all;
  for(auto it=pl.inventory().iterator(Inventory::T_Inventory); it.isValid(); ++it) {
    auto* sym = vm.find_symbol_by_index(uint32_t(it->clsId()));
    if(sym==nullptr || !isTravelling(upper(sym->name())))
      continue;
    all[it->clsId()] += it.count();
    }
  for(auto& [id,count]:all)
    pl.delItem(id,uint32_t(count));
  }

static int32_t itemDamage(const zenkit::IItem& it) {
  int32_t sum = 0;
  for(auto d:it.damage)
    sum += d;
  return std::max(sum, it.damage_total);
  }

static bool isSyncVar(const zenkit::DaedalusSymbol& s) {
  return s.type()==zenkit::DaedalusDataType::INT && !s.is_const() && !s.is_member() && s.count()>0 && s.name().find('.')==std::string::npos;
  }

void SagaHero::applyVars(GameSession& game) const {
  auto&      vm   = game.script()->getVm();
  auto*      sync = vm.find_symbol_by_name("SAGA_ZGODNE");
  if(sync==nullptr)
    return;
  const bool part2 = Gothic::inst().sagaPart()==2;
  const std::string copy = part2 ? "G1_" : "G2_"; // copies in this part
  const std::string back = part2 ? "G2_" : "G1_"; // copies in the part, that hero has left
  int changed = 0;
  for(uint32_t id=0; id<vm.symbols().size(); ++id) {
    auto* s = vm.find_symbol_by_index(id);
    if(s==nullptr || !isSyncVar(*s))
      continue;
    const auto name = upper(s->name());
    const auto src  = vars.find(name.starts_with(copy) ? name.substr(copy.size()) : back+name);
    if(src==vars.end())
      continue;
    for(uint32_t i=0; i<s->count() && i<src->second.size(); ++i) {
      if(s->get_int(uint16_t(i))==src->second[i])
        continue;
      s->set_int(src->second[i],uint16_t(i));
      ++changed;
      }
    }
  sync->set_int(1);
  Log::i("[saga] variables, that came with the hero: ",changed);
  }

void SagaHero::applyPast(GameSession& game) const {
  auto& w = game.script()->story().stories();
  if(camp!=0)
    w.setFlag("oboz",camp);
  std::string list;
  for(auto& i:fallen) {
    w.setFlag("zginal_"+i,1);
    list += " "+i;
    }
  Log::i("[saga] camp of the hero: ",camp,", dead in the colony:",list);
  }

std::string_view Saga::personOf(std::string_view instance) {
  // instances of part 1; names are flags zginal_<name> in opowiesci/watki.txt
  static const std::pair<std::string_view,std::string_view> people[] = {
    {"PC_THIEF","diego"},{"PC_FIGHTER","gorn"},{"PC_FIGHTERFM","gorn"},{"PC_MAGE","milten"},{"PC_PSIONIC","lester"},
    {"EBR_105_RAVEN","kruk"},{"GRD_200_THORUS","thorus"},{"GRD_233_BLOODWYN","bloodwyn"},{"GRD_210_SCATTY","scatty"},
    {"STT_311_FISK","fisk"},{"STT_329_DEXTER","dexter"},{"STT_336_CAVALORN","cavalorn"},{"VLK_538_HUNO","huno"},{"VLK_581_SNAF","snaf"},
    {"VLK_586_GRIMES","grimes"},{"SLD_700_LEE","lee"},{"SLD_728_JARVIS","jarvis"},{"SLD_737_TORLOF","torlof"},{"SLD_709_CORD","cord"},
    {"ORG_801_LARES","lares"},{"ORG_833_BUSTER","buster"},{"ORG_855_WOLF","wilk"},{"ORG_873_CIPHER","cipher"},
    {"GUR_1202_CORANGAR","angar"},{"NOV_1357_FORTUNO","fortuno"},
    {"KDW_600_SATURAS","saturas"},{"KDW_601_MYXIR","myxir"},{"KDW_602_MERDARION","merdarion"},{"KDW_603_NEFARIUS","nefarius"},
    {"KDW_604_CRONOS","cronos"},{"KDW_605_RIORDIAN","riordian"},{"ORC_2200_SHAMAN","ur_shak"},
    };
  const auto name = upper(instance);
  for(auto& [sym,who]:people)
    if(sym==name)
      return who;
  return "";
  }

const std::vector<std::pair<std::string_view,std::string_view>>& Saga::sharedItems() {
  // only things, that are really the same: rice is not bread, serafis is not a blue plant. First name wins, if several have one counterpart
  static const std::vector<std::string_view> names = {
    "ITMWPICKAXE",
    "ITMIFLASK","ITMIHAMMER","ITMILUTE","ITMIBRUSH","ITMISCOOP","ITMISTOMPER","ITMI_STUFF_PAN_01","ITMI_ALCHEMY_SULPHUR_01",
    "ITFOAPPLE","ITFOBEER","ITFO_OM_BEER_01","ITFOBOOZE","ITFOWINE","ITFOCHEESE","ITFOLOAF","ITFOSOUP","ITFOMUTTON","ITFO_MUTTON_01","ITFOMUTTONRAW",
    "ITFO_POTION_WATER_01","ITFO_POTION_HEALTH_01","ITFO_POTION_HEALTH_02","ITFO_POTION_HEALTH_03","ITFO_POTION_MANA_01","ITFO_POTION_MANA_02","ITFO_POTION_MANA_03",
    "ITFO_WINEBERRYS_01","ITFO_PLANTS_BERRYS_01","ITFO_PLANTS_HERB_01","ITFO_PLANTS_HERB_02","ITFO_PLANTS_HERB_03",
    "ITFO_PLANTS_MUSHROOM_01","ITFO_PLANTS_MUSHROOM_02","ITMI_PLANTS_SWAMPHERB_01","ITMIJOINT_2","ITMIJOINT_1","ITMIJOINT_3",
    "ITAT_TEETH_01","ITAT_CLAWS_01","ITAT_WOLF_01","ITAT_WOLF_02","ITAT_BLOODFLY_01","ITAT_BLOODFLY_02","ITAT_CRAWLER_01","ITAT_CRAWLER_02",
    "ITAT_LURKER_01","ITAT_LURKER_02","ITAT_SHADOW_01","ITAT_SHADOW_02","ITAT_SWAMPSHARK_01","ITAT_SWAMPSHARK_02","ITAT_TROLL_01","ITAT_TROLL_02",
    "ITAT_MEATBUG_01","ITAT_WARAN_01","ITAT_STONEGOLEM_01","ITAT_FIREGOLEM_01","ITAT_ICEGOLEM_01",
    };
  static const auto ret = [](){
    std::vector<std::pair<std::string_view,std::string_view>> r;
    for(auto n:names)
      if(auto i=sagaItems.find(n); i!=sagaItems.end())
        r.emplace_back(i->first,i->second);
    return r;
    }();
  return ret;
  }

SagaHero SagaHero::capture(GameSession& game) {
  SagaHero h;
  auto*    pl = game.player();
  if(pl==nullptr)
    return h;
  auto& vm = game.script()->getVm();
  const bool part2 = Gothic::inst().sagaPart()==2;
  game.script()->finishPotion(); // bonus of a timed potion must not become permanent
  h.hour   = game.time().hour();
  h.minute = game.time().minute();
  h.chapters = game.sagaChapters();
  h.multi    = game.multiHero();
  if(!part2) {
    auto& dead = game.fallenPeople();
    h.fallen.assign(dead.begin(),dead.end());
    switch(pl->trueGuild()) {
      case GIL_G1_EBR: case GIL_G1_GRD: case GIL_G1_STT: case GIL_G1_KDF: case GIL_G1_VLK:
        h.camp = 1;
        break;
      case GIL_G1_KDW: case GIL_G1_SLD: case GIL_G1_ORG: case GIL_G1_BAU: case GIL_G1_SFB:
        h.camp = 2;
        break;
      case GIL_G1_GUR: case GIL_G1_NOV: case GIL_G1_TPL:
        h.camp = 3;
        break;
      default:
        break;
      }
    }

  // items + take off everything, to not count bonuses of rings twice
  std::vector<size_t> worn;
  for(auto it=pl->inventory().iterator(Inventory::T_Inventory); it.isValid(); ++it) {
    auto& data = it->handle();
    auto* sym  = vm.find_symbol_by_index(uint32_t(it->clsId()));
    if(sym==nullptr)
      continue;
    // equipped part of a stack is a separate entry of iterator
    Itm i;
    i.sym      = upper(sym->name());
    i.name     = data.name;
    i.count    = int32_t(it.count());
    i.mainFlag = data.main_flag;
    i.flags    = int32_t(data.flags);
    i.value    = data.value;
    i.damage   = itemDamage(data);
    i.prot     = data.protection[zenkit::DamageType::EDGE];
    i.equipped = it.isEquipped();
    i.slot     = it->slot();
    if(part2)
      i.colony = colonyItem(*game.script(),i.sym);
    if(i.equipped)
      worn.push_back(it->clsId());
    h.items.push_back(std::move(i));
    }
  for(auto id:worn)
    for(int r=0; r<2; ++r) // two rings of same kind
      pl->unequipItem(id);

  auto& npc = pl->handle();
  h.level   = npc.level;
  h.exp     = npc.exp;
  h.expNext = npc.exp_next;
  h.lp      = npc.lp;
  for(size_t i=0; i<h.atr.size(); ++i)
    h.atr[i] = npc.attribute[i];
  for(size_t i=0; i<h.talent.size(); ++i)
    h.talent[i] = pl->talentSkill(Talent(i));
  for(size_t i=0; i<h.hitChance.size(); ++i)
    h.hitChance[i] = pl->hitChance(Talent(i+1));
  if(part2) {
    auto* arr = vm.find_symbol_by_name("PLAYER_TALENT_TAKEANIMALTROPHY");
    for(size_t i=0; i<h.trophy.size() && arr!=nullptr; ++i)
      for(auto* g2:sagaTrophy[i].g2) {
        auto* id = g2==nullptr ? nullptr : vm.find_symbol_by_name(g2);
        if(id!=nullptr && id->get_int()>=0 && uint32_t(id->get_int())<arr->count() && arr->get_int(uint16_t(id->get_int()))!=0)
          h.trophy[i] = true;
        }
    for(auto& s:vm.symbols())
      if(auto name = upper(s.name()); name.starts_with("G1_") && name.find('.')==std::string::npos)
        h.travels.push_back(name.substr(3));
    for(auto& [g1,g2]:sagaItems)
      if(game.script()->findSymbolIndex(g2)!=size_t(-1))
        h.travels.push_back(std::string(g1));
    std::sort(h.travels.begin(),h.travels.end());
    } else {
    for(size_t i=0; i<h.trophy.size(); ++i)
      if(auto* s = vm.find_symbol_by_name(sagaTrophy[i].g1))
        h.trophy[i] = s->get_int()!=0;
    for(auto& s:vm.symbols())
      if(auto name = upper(s.name()); name.starts_with("G2_") && name.find('.')==std::string::npos)
        h.travels.push_back(name.substr(3));
    std::sort(h.travels.begin(),h.travels.end());
    }

  // copies count only if they were synced once: in a save of older version they are empty
  auto*      sync   = vm.find_symbol_by_name("SAGA_ZGODNE");
  const bool synced = sync!=nullptr && sync->get_int()!=0;
  for(auto& s:vm.symbols()) {
    if(!isSyncVar(s))
      continue;
    auto name = upper(s.name());
    // own potions have no older version: always valid
    if(name.starts_with(part2 ? "G1_" : "G2_") && !synced && !name.starts_with("G2_AL_"))
      continue;
    std::vector<int32_t> v(s.count());
    for(size_t i=0; i<v.size(); ++i)
      v[i] = s.get_int(uint16_t(i));
    h.vars.emplace(std::move(name),std::move(v));
    }

  auto& log = game.script()->questLog();
  for(size_t i=0; i<log.questCount(); ++i) {
    auto& q = log.quest(i);
    Quest r;
    r.name    = q.name;
    r.status  = uint8_t(q.status);
    r.mission = q.section==QuestLog::Mission;
    if(!q.entry.empty())
      r.last = q.entry.back();
    h.quests.push_back(std::move(r));
    }

  Log::i("[saga] hero leaves part ",part2 ? 2 : 1,": level=",h.level," exp=",h.exp," lp=",h.lp," str=",h.atr[ATR_STRENGTH]," dex=",h.atr[ATR_DEXTERITY],
         " hp=",h.atr[ATR_HITPOINTSMAX]," mana=",h.atr[ATR_MANAMAX]," items=",int(h.items.size())," quests=",int(h.quests.size()));
  return h;
  }

namespace {
struct Candidate {
  std::string name;
  size_t      id       = 0;
  int32_t     mainFlag = 0;
  int32_t     flags    = 0;
  int32_t     damage   = 0;
  int32_t     str=0, dex=0;
  };
}

static std::vector<Candidate> weaponList(GameScript& script) {
  std::vector<Candidate> ret;
  auto& vm     = script.getVm();
  auto  banned = [](const std::string& n) {
    for(auto i:{"_MIS","BELIAR","BLESSED","ADDON","ALRIK","FRANCIS","MALETHS","RANGERSTAFF","ORC","TEST"})
      if(n.find(i)!=std::string::npos)
        return true;
    return false;
    };
  for(uint32_t id=0; id<vm.symbols().size(); ++id) {
    auto* sym = vm.find_symbol_by_index(id);
    if(sym==nullptr || sym->type()!=zenkit::DaedalusDataType::INSTANCE)
      continue;
    auto name = upper(sym->name());
    if((name.rfind("ITMW_",0)!=0 && name.rfind("ITRW_",0)!=0) || name.find('.')!=std::string::npos || banned(name))
      continue;
    try {
      auto      it = vm.init_instance<zenkit::IItem>(sym);
      Candidate c;
      c.name     = std::move(name);
      c.id       = id;
      c.mainFlag = it->main_flag;
      c.flags    = int32_t(it->flags);
      c.damage   = itemDamage(*it);
      for(size_t i=0; i<zenkit::IItem::condition_count; ++i) {
        if(it->cond_atr[i]==ATR_STRENGTH)
          c.str = std::max(c.str, it->cond_value[i]);
        if(it->cond_atr[i]==ATR_DEXTERITY)
          c.dex = std::max(c.dex, it->cond_value[i]);
        }
      if(c.damage>0 && it->value>0)
        ret.push_back(std::move(c));
      }
    catch(const std::exception& e) {
      Log::e("[saga] item \"",name,"\": ",e.what());
      }
    }
  return ret;
  }

static const Candidate* nearestWeapon(const std::vector<Candidate>& list, const SagaHero::Itm& src, const SagaHero& h) {
  const int32_t clsMain = ITM_CAT_NF|ITM_CAT_FF;
  const int32_t clsFlg  = ITM_2HD_AXE|ITM_2HD_SWD|ITM_CROSSBOW|ITM_BOW;
  const bool    axe     = (src.flags & (ITM_AXE|ITM_2HD_AXE))!=0;

  const Candidate* best  = nullptr;
  int32_t          bestV = 0;
  for(auto& c:list) {
    if((c.mainFlag&clsMain)!=(src.mainFlag&clsMain))
      continue;
    const bool src2 = (src.flags & (ITM_2HD_AXE|ITM_2HD_SWD))!=0;
    const bool dst2 = (c.flags   & (ITM_2HD_AXE|ITM_2HD_SWD))!=0;
    if(src2!=dst2 || ((src.flags&clsFlg)&(ITM_CROSSBOW|ITM_BOW))!=((c.flags&clsFlg)&(ITM_CROSSBOW|ITM_BOW)))
      continue;
    int32_t v = std::abs(c.damage-src.damage)*10;
    if(((c.flags & (ITM_AXE|ITM_2HD_AXE))!=0)!=axe)
      v += 40;
    // hero must be able to keep using it
    if(c.str>h.atr[ATR_STRENGTH] || c.dex>h.atr[ATR_DEXTERITY])
      v += 100000;
    if(best==nullptr || v<bestV) {
      best  = &c;
      bestV = v;
      }
    }
  return best;
  }

void SagaHero::apply(GameSession& game, Mode mode) const {
  auto* pl = game.player();
  if(pl==nullptr || level<0 || atr[ATR_HITPOINTSMAX]<=0)
    return;

  auto& script = *game.script();
  auto& vm     = script.getVm();
  auto& npc    = pl->handle();

  const bool merge  = mode==Mode::MergeFinale || mode==Mode::MergePass;
  const bool byPass = mode==Mode::Pass        || mode==Mode::MergePass;
  if(merge) {
    unequipAll(*pl);
    dropItems(*pl,vm,[&](const std::string& sym) { return isTakenFromKhorinis(script,sym,travels,game.itemRules()); });
    }

  applyVars(game);

  // counters, used by teachers of part 2 to compute price of training
  auto call = [&](std::string_view fn, int32_t a, int32_t b) {
    auto* sym = vm.find_symbol_by_name(fn);
    if(sym==nullptr || b<=0)
      return;
    try {
      vm.call_function(sym, pl->handlePtr(), a, b);
      }
    catch(const std::exception& e) {
      Log::e("[saga] ",fn,": ",e.what());
      }
    };
  call("B_RaiseRealAttributeLearnCounter", ATR_STRENGTH,  atr[ATR_STRENGTH] -npc.attribute[ATR_STRENGTH]);
  call("B_RaiseRealAttributeLearnCounter", ATR_DEXTERITY, atr[ATR_DEXTERITY]-npc.attribute[ATR_DEXTERITY]);
  call("B_RaiseRealAttributeLearnCounter", ATR_MANAMAX,   atr[ATR_MANAMAX]  -npc.attribute[ATR_MANAMAX]);

  npc.level    = level;
  npc.exp      = exp;
  npc.exp_next = std::max(expNext,500);
  npc.lp       = lp;
  for(size_t i=0; i<atr.size(); ++i)
    npc.attribute[i] = atr[i];
  if(mode!=Mode::MergePass) {
    // three weeks later: healed by Xardas
    npc.attribute[ATR_HITPOINTS] = npc.attribute[ATR_HITPOINTSMAX];
    npc.attribute[ATR_MANA]      = npc.attribute[ATR_MANAMAX];
    }
  npc.attribute[ATR_HITPOINTS] = std::clamp(npc.attribute[ATR_HITPOINTS],1,npc.attribute[ATR_HITPOINTSMAX]);

  // fighting: levels of part 1 vs percents of part 2 (30% - trained, 60% - master)
  for(auto t:{TALENT_1H,TALENT_2H,TALENT_BOW,TALENT_CROSSBOW}) {
    static const int32_t perc[3] = {10,30,60};
    const int32_t need = perc[std::clamp(talent[t],0,2)];
    call("B_RaiseFightTalent", int32_t(t), need-pl->hitChance(t));
    // books of part 2, that hero has read in the colony
    call("B_RaiseFightTalent", int32_t(t), hitChance[size_t(t)-1]);
    }
  if(talent[TALENT_PICKLOCK]>0)
    pl->setTalentSkill(TALENT_PICKLOCK,1);
  if(talent[TALENT_PICKPOCKET_G1]>0)
    pl->setTalentSkill(TALENT_PICKPOCKET,1);
  if(talent[TALENT_SNEAK]>0)
    pl->setTalentSkill(TALENT_SNEAK,1);
  if(talent[TALENT_ACROBAT]>0 || atr[ATR_DEXTERITY]>=90)
    pl->setTalentSkill(TALENT_ACROBAT,1);
  if(talent[TALENT_MAGE]>0)
    pl->setTalentSkill(TALENT_MAGE,std::max(pl->talentSkill(TALENT_MAGE),std::min(talent[TALENT_MAGE],6)));

  if(auto* arr = vm.find_symbol_by_name("PLAYER_TALENT_TAKEANIMALTROPHY")) {
    bool any = false;
    for(size_t i=0; i<trophy.size(); ++i) {
      if(!trophy[i])
        continue;
      for(auto* g2:sagaTrophy[i].g2) {
        auto* id = g2==nullptr ? nullptr : vm.find_symbol_by_name(g2);
        if(id==nullptr || id->get_int()<0 || uint32_t(id->get_int())>=arr->count())
          continue;
        arr->set_int(1,uint16_t(id->get_int()));
        any = true;
        }
      }
    if(any)
      pl->setTalentSkill(TALENT_TAKEANIMALTROPHY,1);
    }

  // inventory
  struct Wear { size_t id; uint8_t slot; };
  std::vector<Wear> wear;
  const auto        weapons = weaponList(script);
  int64_t           gold    = 0;
  for(auto& i:items) {
    if(isOldCoin(i.sym)) {
      gold += std::max(i.count,1);
      Log::i("[saga] item: ",i.sym," x",i.count," -> gold");
      continue;
      }
    // colony version of an item, if there is one; next to those of part 2
    size_t dst = script.findSymbolIndex(i.sym.starts_with("G2_") ? i.sym.substr(3) : "G1_"+i.sym);
    if(auto m=sagaItems.find(i.sym); dst==size_t(-1) && m!=sagaItems.end())
      dst = script.findSymbolIndex(m->second);
    if(dst==size_t(-1) && byPass) {
      Log::i("[saga] item: ",i.sym," x",i.count," stays in the colony");
      continue;
      }
    if(dst==size_t(-1) && (i.mainFlag&(ITM_CAT_NF|ITM_CAT_FF))!=0) {
      if(auto* w = nearestWeapon(weapons,i,*this))
        dst = w->id;
      }
    if(dst==size_t(-1)) {
      // keys, letters, focus-stones: useless outside of colony. Rest is sold, by price of a trader
      if((i.flags&ITM_MISSION)==0)
        gold += int64_t(i.value)*i.count/3;
      Log::i("[saga] item: ",i.sym," x",i.count," -> gold/left behind");
      continue;
      }
    if(pl->addItem(dst,size_t(std::max(i.count,1)))==nullptr) {
      Log::e("[saga] unable to add item for ",i.sym);
      continue;
      }
    if(i.equipped)
      wear.push_back({dst,i.slot});
    Log::i("[saga] item: ",i.sym," x",i.count," -> ",vm.find_symbol_by_index(uint32_t(dst))->name(), i.equipped ? " (equipped)" : "");
    }
  if(gold>0) {
    if(auto* g = script.goldId())
      pl->addItem(g->index(),size_t(gold));
    }
  // it was worn already: no check of requirements, a bonus of an amulet may be not there yet
  for(auto& w:wear)
    pl->useItem(w.id,w.slot,true);

  // quest log of the colony, as one topic in notes. Text is in cp1250, same as scripts
  if(!quests.empty() && !merge) {
    static const std::string_view topic = "Kolonia Karna - kronika";
    auto& log = script.questLogRef();
    log.add(topic,QuestLog::Note);
    for(auto& q:quests) {
      if(!q.mission)
        continue;
      std::string_view st = "w toku";
      if(q.status==uint8_t(QuestLog::Status::Success))
        st = "wykonane";
      else if(q.status==uint8_t(QuestLog::Status::Failed))
        st = "nieudane";
      else if(q.status==uint8_t(QuestLog::Status::Obsolete))
        st = "nieaktualne";
      std::string txt = q.name + " (" + std::string(st) + ")";
      if(!q.last.empty())
        txt += ": " + q.last;
      log.addEntry(topic,txt);
      }
    }

  Log::i("[saga] hero arrives in Khorinis: level=",npc.level," exp=",npc.exp,"/",npc.exp_next," lp=",npc.lp,
         " str=",npc.attribute[ATR_STRENGTH]," dex=",npc.attribute[ATR_DEXTERITY]," hp=",npc.attribute[ATR_HITPOINTSMAX]," mana=",npc.attribute[ATR_MANAMAX],
         " 1h=",pl->hitChance(TALENT_1H)," 2h=",pl->hitChance(TALENT_2H)," circle=",pl->talentSkill(TALENT_MAGE)," gold=",int(gold));
  }

void SagaHero::applyColony(GameSession& game) const {
  auto* pl = game.player();
  if(pl==nullptr || atr[ATR_HITPOINTSMAX]<=0)
    return;
  auto& script = *game.script();
  auto& vm     = script.getVm();
  auto& npc    = pl->handle();

  applyVars(game);
  // percents of part 2 are levels here, see below; what is left is bonus of things, that hero wears
  std::fill(std::begin(npc.hitchance),std::end(npc.hitchance),0);

  // things without counterpart in part 2 never left the colony
  unequipAll(*pl);
  dropItems(*pl,vm,[&](const std::string& sym) { return isTakenFromColony(sym,travels,game.itemRules()); });

  npc.level    = level;
  npc.exp      = exp;
  npc.exp_next = expNext;
  npc.lp       = lp;
  for(size_t i=0; i<atr.size(); ++i)
    npc.attribute[i] = atr[i];
  npc.attribute[ATR_HITPOINTS] = std::clamp(npc.attribute[ATR_HITPOINTS],1,npc.attribute[ATR_HITPOINTSMAX]);

  auto raise = [&](Talent t, int32_t lvl) {
    if(lvl>pl->talentSkill(t))
      pl->setTalentSkill(t,lvl);
    };
  for(size_t i=0; i<hitChance.size(); ++i)
    raise(Talent(i+1), hitChance[i]>=60 ? 2 : (hitChance[i]>=30 ? 1 : 0));
  raise(TALENT_PICKLOCK, std::min(talent[TALENT_PICKLOCK],1));
  raise(Talent(TALENT_PICKPOCKET_G1), std::min(talent[TALENT_PICKPOCKET],1));
  raise(TALENT_SNEAK,    std::min(talent[TALENT_SNEAK],1));
  raise(TALENT_ACROBAT,  std::min(talent[TALENT_ACROBAT],1));
  raise(TALENT_MAGE,     std::min(talent[TALENT_MAGE],6));
  for(size_t i=0; i<trophy.size(); ++i)
    if(auto* s = vm.find_symbol_by_name(sagaTrophy[i].g1); s!=nullptr && trophy[i])
      s->set_int(1);

  struct Wear { size_t id; uint8_t slot; };
  std::vector<Wear> wear;
  for(auto& i:items) {
    const size_t dst = script.findSymbolIndex(i.colony);
    if(dst==size_t(-1)) {
      Log::i("[saga] item: ",i.sym," x",i.count," stays in Khorinis");
      continue;
      }
    if(pl->addItem(dst,size_t(std::max(i.count,1)))==nullptr) {
      Log::e("[saga] unable to add item for ",i.sym);
      continue;
      }
    if(i.equipped)
      wear.push_back({dst,i.slot});
    Log::i("[saga] item: ",i.sym," x",i.count," -> ",i.colony, i.equipped ? " (equipped)" : "");
    }
  // it was worn already: no check of requirements, a bonus of an amulet may be not there yet
  for(auto& w:wear)
    pl->useItem(w.id,w.slot,true);
  Log::i("[saga] hero is back in the colony: level=",npc.level," exp=",npc.exp," lp=",npc.lp," str=",npc.attribute[ATR_STRENGTH]);
  }

int Saga::savePart(std::string_view file) {
  try {
    RFile          f(file);
    Serialize      s(f);
    SaveGameHeader hdr;
    if(!s.setEntry("header"))
      return 0;
    s.read(hdr);
    return hdr.isGothic2==1 ? 1 : 2;
    }
  catch(...) {
    return 0;
    }
  }

int Saga::lastPlayedPart() {
  int                             part = 1;
  std::filesystem::file_time_type last = {};
  for(int i=0; i<=20; ++i) {
    const std::string  name = CommandLine::saveFile(i);
    std::error_code    err;
    const auto         time = std::filesystem::last_write_time(name,err);
    if(err || time<=last)
      continue;
    if(const int p = savePart(name)) {
      last = time;
      part = p;
      }
    }
  return part;
  }

Saga::Pass Saga::passState(const Npc& hero) {
  // same volume as OW_2_NW_ORETRAIL in part 2
  const auto p = hero.position();
  if(p.x<5895 || p.x>8270 || p.y<6227 || p.y>7212)
    return Pass::Away;
  if(p.z>41900 && p.z<43000)
    return Pass::Leave;
  if(p.z>40300 && p.z<=41900)
    return Pass::Near;
  return Pass::Away;
  }

void Saga::hideRune(GameSession& game) {
  auto*        w    = game.world();
  auto&        vm   = game.script()->getVm();
  auto*        flag = vm.find_symbol_by_name("SAGA_PASS_DANA");
  const size_t rune = game.script()->findSymbolIndex("ITARRUNETELEPORT_PASS");
  if(w==nullptr || flag==nullptr || rune==size_t(-1) || flag->get_int()!=0)
    return;
  flag->set_int(1);
  // locked chest at the top of the fortress
  const Vec3   top   = {19927.f,10676.f,-37650.f};
  Interactive* chest = nullptr;
  for(uint32_t i=0; auto* m = w->mobsiById(i); ++i)
    if(m->isContainer() && (m->position()-top).length()<3000.f &&
       (chest==nullptr || (m->position()-top).length()<(chest->position()-top).length()))
      chest = m;
  if(chest==nullptr) {
    Log::e("[saga] no chest for the rune of the pass");
    if(auto* pl = game.player())
      pl->addItem(rune,1);
    return;
    }
  chest->inventory().addItem(rune,1,*w);
  Log::i("[saga] rune of the pass is in the chest ",w->mobsiId(chest));
  }

void Saga::testRunes(GameSession& game) {
  static const bool on = std::filesystem::exists("testy.txt");
  auto*             pl = game.player();
  if(!on || pl==nullptr)
    return;
  const size_t rune = game.script()->findSymbolIndex(Gothic::inst().sagaPart()==1 ? "ITARRUNETELEPORT_PASS" : "ITRU_TELEPORTPASSNW");
  if(rune==size_t(-1) || pl->itemCount(rune)>0)
    return;
  pl->addItem(rune,1);
  Log::i("[saga] rune for tests, part ",Gothic::inst().sagaPart());
  }

void Saga::closeChapter(GameSession& game) {
  if(auto* s = game.script()->getVm().find_symbol_by_name("KAPITEL"))
    s->set_int(ChapterFallen);
  Log::i("[saga] hidden chapter ",int(ChapterFallen));
  }

void Saga::arriveByPass(GameSession& game, bool first) {
  auto* pl = game.player();
  auto* w  = game.world();
  auto* pt = w!=nullptr ? w->findPoint("NW_PASS_SECRET_14",false) : nullptr;
  if(pl==nullptr || pt==nullptr) {
    Log::e("[saga] no way to the pass of Khorinis");
    return;
    }
  pl->setPosition(pt->position());
  pl->setDirection(pt->direction());
  pl->updateTransform();
  game.script()->story().setBarrier(true);
  if(!first) {
    Log::i("[saga] hero came by the pass once again");
    return;
    }
  auto& log = game.script()->questLogRef();
  log.add("Kolonia Karna - kronika",QuestLog::Note);
  const char* next = Fabula::isEnabled() ? "Bariera nadal stoi, a moi znajomi zostali za nią. W Khorinis nikt nie wie, co się tam naprawdę dzieje. Do miasta idzie się drogą w dół." :
                                            "Xardas ma wieżę niedaleko miasta Khorinis. Powinienem do niego zajrzeć.";
  log.addEntry("Kolonia Karna - kronika",PastaTexts::toCp1250(std::string("Kolonia została za mną, ale nie wszystko tam skończyłem. Wyszedłem przez przełęcz nad placem wymian. ")+next));
  Log::i("[saga] hero came by the pass");
  }

Saga::Snapshot Saga::snapshot(GameSession& game) {
  // no snapshot inside of a snapshot
  const auto other = game.otherPart();
  game.setOtherPart(nullptr);
  auto ret = std::make_shared<std::vector<uint8_t>>();
  try {
    MemWriter f(*ret);
    Serialize s(f);
    game.save(s,passSaveName(),Pixmap(16,16,TextureFormat::RGBA8));
    }
  catch(...) {
    game.setOtherPart(other);
    throw;
    }
  game.setOtherPart(other);
  Log::i("[saga] snapshot of part ",Gothic::inst().sagaPart(),": ",ret->size()/1024," KB");
  return ret;
  }

std::unique_ptr<GameSession> Saga::restore(const Snapshot& snap) {
  MemReader f(*snap);
  Serialize s(f);
  return std::unique_ptr<GameSession>(new GameSession(s));
  }

bool Saga::isColonyOpen(const GameSession& game) {
  return game.otherPart()!=nullptr || game.script()->story().isColonyOpen();
  }

std::string_view Saga::passSaveName() {
  static const std::string name = PastaTexts::toCp1250("Kolonia przed wyjściem");
  return name;
  }

Saga::Snapshot Saga::findColony() {
  std::string                     best;
  std::filesystem::file_time_type last = {};
  for(int i=0; i<=20; ++i) {
    const std::string name = CommandLine::saveFile(i);
    std::error_code   err;
    const auto        time = std::filesystem::last_write_time(name,err);
    if(err || (!best.empty() && time<=last))
      continue;
    try {
      RFile          f(name);
      Serialize      s(f);
      SaveGameHeader hdr;
      if(!s.setEntry("header"))
        continue;
      s.read(hdr);
      if(hdr.isGothic2!=1 || hdr.name!=passSaveName())
        continue;
      best = name;
      last = time;
      }
    catch(...) {
      }
    }
  if(best.empty())
    return nullptr;
  try {
    RFile f(best);
    auto  ret = std::make_shared<std::vector<uint8_t>>(f.size());
    if(f.read(ret->data(),ret->size())!=ret->size())
      return nullptr;
    Log::i("[saga] colony is taken from ",best);
    return ret;
    }
  catch(...) {
    return nullptr;
    }
  }

// walk through the tunnel: same time of the day on the other side
static void passTime(GameSession& game, const SagaHero& hero) {
  const auto now = game.time();
  gtime      t(now.day(),hero.hour,hero.minute);
  if(t<now)
    t = gtime(now.day()+1,hero.hour,hero.minute);
  game.setTime(t);
  }

auto Saga::toColony(const SagaHero& hero, const Snapshot& colony, const Snapshot& khorinis) -> std::unique_ptr<GameSession> {
  auto w = restore(colony);
  hero.applyColony(*w);
  passTime(*w,hero);
  w->setOtherPart(khorinis);
  w->setSagaChapters(hero.chapters); w->multiHero() = hero.multi;

  // hero was saved, when he was leaving: same place, face to the colony
  if(auto* pl = w->player(); pl!=nullptr && passState(*pl)!=Pass::Away) {
    pl->setDirection(Vec3(0,0,-1));
    pl->clearSpeed();
    pl->updateTransform();
    }
  return w;
  }

auto Saga::toKhorinis(const SagaHero& hero, const Snapshot& colony, const Snapshot& khorinis, bool byPass, const std::string& world) -> std::unique_ptr<GameSession> {
  if(khorinis==nullptr) {
    std::unique_ptr<GameSession> w(new GameSession(world));
    hero.apply(*w,byPass ? SagaHero::Mode::Pass : SagaHero::Mode::Finale);
    hero.applyPast(*w);
    if(byPass)
      arriveByPass(*w,true);
    w->setOtherPart(colony);
    w->setSagaChapters(hero.chapters); w->multiHero() = hero.multi;
    return w;
    }

  // people, who come to Khorinis with the fall of the barrier: a new game knows their places
  struct Place { uint32_t id; std::string at; };
  std::vector<Place> people;
  if(!byPass) {
    GameSession fresh{std::string(world)};
    auto&       list = fresh.script()->story().barrierPeople();
    auto&       w    = *fresh.world();
    for(uint32_t i=0; i<w.npcCount(); ++i)
      if(auto* n = w.npcById(i); n!=nullptr && std::binary_search(list.begin(),list.end(),uint32_t(n->instanceSymbol())))
        people.push_back({uint32_t(n->instanceSymbol()),n->handle().wp});
    }

  auto w = restore(khorinis);
  hero.apply(*w,byPass ? SagaHero::Mode::MergePass : SagaHero::Mode::MergeFinale);
  hero.applyPast(*w);
  passTime(*w,hero);
  w->setOtherPart(colony);
  w->setSagaChapters(hero.chapters); w->multiHero() = hero.multi;
  if(byPass) {
    arriveByPass(*w,false);
    return w;
    }

  w->script()->story().setBarrier(false);
  auto& wx = *w->world();
  for(auto& i:people) {
    bool here = false;
    for(uint32_t r=0; r<wx.npcCount() && !here; ++r)
      here = wx.npcById(r)!=nullptr && uint32_t(wx.npcById(r)->instanceSymbol())==i.id;
    if(!here && wx.addNpc(size_t(i.id),i.at)==nullptr)
      Log::e("[saga] unable to bring ",i.id," to Khorinis");
    }
  if(auto* pl = w->player()) {
    auto& pt = wx.startPoint();
    pl->setPosition (pt.position());
    pl->setDirection(pt.direction());
    pl->clearSpeed();
    pl->updateTransform();
    }
  w->script()->questLogRef().addEntry("Kolonia Karna - kronika",PastaTexts::toCp1250("Bariera upadła, a Śniący przepadł. Przez przełęcz idzie się teraz do Górniczej Doliny, ale starej Kolonii już tam nie ma."));
  Log::i("[saga] barrier has fallen, people back in Khorinis: ",people.size());
  return w;
  }
