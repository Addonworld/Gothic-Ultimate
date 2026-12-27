// Gothic Saga: zrzut skryptow Daedalus (.DAT) do czytelnej postaci
#include <zenkit/DaedalusScript.hh>
#include <zenkit/CutsceneLibrary.hh>
#include <zenkit/Stream.hh>
#include <zenkit/Archive.hh>
#include <cstdio>
#include <string>
#include <vector>
using namespace zenkit;

static std::string lit(const DaedalusSymbol& s, unsigned i=0) {
  try {
    if(s.type()==DaedalusDataType::STRING && s.is_const()) return "\""+s.get_string(uint16_t(i))+"\"";
    if(s.type()==DaedalusDataType::INT    && s.is_const()) return s.name()+"="+std::to_string(s.get_int(uint16_t(i)));
    } catch(...) {}
  return s.name();
  }

int main(int argc,char** argv) {
  if(argc<3) return 1;
  std::string mode=argv[1];
  auto rd = Read::from(std::filesystem::path(argv[2]));
  if(mode=="ou") {
    auto ar=ReadArchive::from(rd.get()); auto lp=ar->read_object<CutsceneLibrary>(GameVersion::GOTHIC_2); auto& l=*lp;
    for(auto& b:l.blocks) if(auto m=b->get_message()) std::printf("%s\t%s\n",b->name.c_str(),m->text.c_str());
    return 0;
    }
  DaedalusScript sc; sc.load(rd.get());
  if(mode=="sym") {
    for(auto& s:sc.symbols())
      std::printf("%u\t%s\t%s\tcnt=%u\text=%d\tparent=%s\n",s.index(),DAEDALUS_DATA_TYPE_NAMES[int(s.type())],s.name().c_str(),unsigned(s.count()),int(s.is_external()),
                  sc.find_symbol_by_index(s.parent())?sc.find_symbol_by_index(s.parent())->name().c_str():"-");
    return 0;
    }
  // asm
  static const std::pair<int,const char*> names[]={{0,"+"},{1,"-"},{2,"*"},{3,"/"},{4,"%"},{5,"|"},{6,"&"},{7,"<"},{8,">"},{9,"="},{11,"||"},{12,"&&"},{13,"<<"},{14,">>"},{15,"<="},{16,"=="},{17,"!="},{18,">="},{19,"+="},{20,"-="},{21,"*="},{22,"/="},{30,"+x"},{31,"neg"},{32,"not"},{33,"~"},{60,"ret"},{70,"s="},{71,"s=="},{72,"f="},{73,"fl="},{74,"inst="}};
  for(auto& s:sc.symbols()) {
    if(s.address()==0 || s.is_external() || s.is_member() || s.type()==DaedalusDataType::CLASS) continue;
    if(s.type()!=DaedalusDataType::FUNCTION && s.type()!=DaedalusDataType::INSTANCE && s.type()!=DaedalusDataType::PROTOTYPE) continue;
    if(s.type()==DaedalusDataType::FUNCTION && !s.is_const()) continue;
    std::printf("\n## %s %s\n",DAEDALUS_DATA_TYPE_NAMES[int(s.type())],s.name().c_str());
    uint32_t pc=s.address(), far=pc;
    for(int n=0;n<200000 && pc<sc.size();++n) {
      auto i=sc.instruction_at(pc);
      auto next=pc+i.size;
      switch(i.op) {
        case DaedalusOpcode::PUSHI: std::printf(" %d",i.immediate); break;
        case DaedalusOpcode::PUSHV: case DaedalusOpcode::PUSHVI: case DaedalusOpcode::GMOVI: case DaedalusOpcode::PUSHVV: {
          auto* q=sc.find_symbol_by_index(i.symbol);
          std::string v = q?lit(*q,i.index):"?";
          if(i.op==DaedalusOpcode::GMOVI) std::printf(" {self:%s}",v.c_str());
          else if(i.index) std::printf(" %s[%d]",v.c_str(),int(i.index)); else std::printf(" %s",v.c_str());
          break; }
        case DaedalusOpcode::BL: { auto* q=sc.find_symbol_by_address(i.address); std::printf(" %s()\n",q?q->name().c_str():"?"); break; }
        case DaedalusOpcode::BE: { auto* q=sc.find_symbol_by_index(i.symbol);    std::printf(" %s()\n",q?q->name().c_str():"?"); break; }
        case DaedalusOpcode::B:  std::printf(" goto@%x\n",i.address); if(i.address>far) far=i.address; break;
        case DaedalusOpcode::BZ: std::printf(" ifnot@%x\n",i.address); if(i.address>far) far=i.address; break;
        default: {
          const char* t="?"; for(auto& x:names) if(x.first==int(i.op)) t=x.second;
          std::printf(" %s",t);
          int o=int(i.op); if((o>=9&&o<=9)||(o>=19&&o<=22)||(o>=70&&o<=74)||o==60) std::printf("\n");
          }
        }
      if(i.op==DaedalusOpcode::RSR && pc>=far) break;
      pc=next;
      if(pc==far) std::printf("@%x:\n",pc);
      }
    }
  }
