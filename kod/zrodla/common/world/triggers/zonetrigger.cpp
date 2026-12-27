#include "zonetrigger.h"

#include <zenkit/vobs/Trigger.hh>
#include <Tempest/Log>

#include "world/objects/npc.h"
#include "world/world.h"

ZoneTrigger::ZoneTrigger(Vob* parent, World &world, const zenkit::VTriggerChangeLevel& trig, Flags flags)
  :AbstractTrigger(parent,world,trig,flags){
  levelName = trig.level_name;
  startVobName = trig.start_vob;
  Tempest::Log::i("[saga] passage to ",levelName," ",startVobName," at ",int((trig.bbox.min.x+trig.bbox.max.x)/2)," ",int(trig.bbox.min.y)," ",int((trig.bbox.min.z+trig.bbox.max.z)/2)," size ",int(trig.bbox.max.x-trig.bbox.min.x)," ",int(trig.bbox.max.z-trig.bbox.min.z));
  }

void ZoneTrigger::onIntersect(Npc &n) {
  onTrigger(TriggerEvent());
  if(n.isPlayer())
    world.triggerChangeWorld(levelName, startVobName);
  }

void ZoneTrigger::onTrigger(const TriggerEvent& evt) {
  AbstractTrigger::onTrigger(evt);
  }
