/*
 * Copyright (C) 2026  David Darras
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

/**
 * @file entrypoint.cc
 * @brief Sango Maker: a ROM hack without code.
 *
 * The files of the data folder (sdmc:/sango/maker) change the game:
 * encounters.txt, trainers.txt, species.txt, story.txt, characters.txt,
 * rules.txt, shops.txt, items.txt and moves.txt (see core::DataFiles), and
 * the files of the editors of the menu (scripts.txt, map_events.txt,
 * zones.txt, texts.txt, maps/, translations/). The menu has all the pages of
 * the library: the editors make the files.
 */

#include "sango.h"
#include "core/data_files.h"
#include "overworld/address.h"
#include "battle/patch/item_extension.h"
#include "pokemon/native/core_data.h"
#include "pokemon/native/item_data.h"
#include "pokemon/native/species_data.h"
#include "pokemon/native/ability_slot.h"
#include "pokemon/native/evolution_data.h"
#include "savedata/native/misc.h"
#include "savedata/native/event_table.h"
#include "savedata/native/repel.h"
#include "savedata/patch/hack_save.h"
#include "pokemon/patch/shiny.h"
#include "battle/patch/item_medicine.h"
#include "pokemon/native/shop_data.h"
#include "core/hook.h"
#include "core/native/process_manager.h"
#include "savedata/native/pokemon_team.h"
#include "savedata/native/item_manager.h"
#include "script/native/engine.h"
#include "script/patch/native_script.h"
#include "ui/log.h"


namespace {
constexpr ItemId kGoldenBottleCap = static_cast<ItemId>(810);
void GoldenCapData(pokemon::ItemData& d) { d.overworld_pocket=1; d.price=60000; }
void SilverCapData(pokemon::ItemData& d) { d.overworld_pocket=1; d.price=10000; }

bool CanUseGoldenBottleCap(const pokemon::CoreData& p) {
  return p.species != SpeciesId::kNone && !p.is_egg &&
      (p.iv_hp != 31 || p.iv_attack != 31 || p.iv_defense != 31 ||
       p.iv_special_attack != 31 || p.iv_special_defense != 31 ||
       p.iv_speed != 31);
}

const c16* UseGoldenBottleCap(pokemon::CoreData& p) {
  p.SetMaxIVs();
  return u"{pokemon} now has perfect IVs!";
}

void RegisterGoldenBottleCap() {
  battle::ItemExtension::AddItem({
      kGoldenBottleCap, u"Golden Bottle Cap",
      u"A golden cap that maximizes all six\nindividual values of a Pokemon.",
      ItemId::kHeartScale, GoldenCapData, nullptr, 0,
      CanUseGoldenBottleCap, UseGoldenBottleCap, nullptr, false});
}

constexpr ItemId kSilverBottleCap = static_cast<ItemId>(811);
// The Bag handler owns this item's interaction. If interception is not
// available, the ordinary medicine path must refuse rather than consume.
bool CanUseSilverBottleCap(const pokemon::CoreData&) { return false; }
const c16* UseSilverBottleCap(pokemon::CoreData&) { return nullptr; }

void RegisterSilverBottleCap() {
  battle::ItemExtension::AddItem({
      kSilverBottleCap, u"Silver Bottle Cap",
      u"Maximizes one selected IV of a\nPokemon.",
      ItemId::kHeartScale, SilverCapData, nullptr, 0,
      CanUseSilverBottleCap, UseSilverBottleCap, nullptr, false});
}

#ifdef GAME_ORAS
// Test 13: only existing Gen VI species and forms. Stable IDs for saves.
constexpr ItemId kIVChecker = static_cast<ItemId>(812);
constexpr ItemId kEVChecker = static_cast<ItemId>(813);
constexpr ItemId kFriendshipChecker = static_cast<ItemId>(814);
constexpr ItemId kBlankCap = static_cast<ItemId>(815);
constexpr ItemId kBlackCap = static_cast<ItemId>(816);
constexpr ItemId kSilverTraining = static_cast<ItemId>(817);
constexpr ItemId kGoldenTraining = static_cast<ItemId>(818);
constexpr ItemId kBlankTraining = static_cast<ItemId>(819);
constexpr ItemId kResetMochi = static_cast<ItemId>(820);
constexpr ItemId kNatureMint = static_cast<ItemId>(821);
constexpr ItemId kAbilityPatch = static_cast<ItemId>(822);
constexpr ItemId kBondCrystal = static_cast<ItemId>(823);
constexpr ItemId kEvolutionPrism = static_cast<ItemId>(824);
constexpr ItemId kFormCrystal = static_cast<ItemId>(825);
constexpr ItemId kShimmeringCrystal = static_cast<ItemId>(826);
constexpr ItemId kExpXS=static_cast<ItemId>(827);
constexpr ItemId kExpS=static_cast<ItemId>(828);
constexpr ItemId kExpM=static_cast<ItemId>(829);
constexpr ItemId kExpL=static_cast<ItemId>(830);
constexpr ItemId kExpXL=static_cast<ItemId>(831);
constexpr ItemId kAdventureJournal=static_cast<ItemId>(832);
constexpr ItemId kRepelCharm=static_cast<ItemId>(833);
constexpr u16 kRepelEnabledFlag=4095;
constexpr u16 kRepelOwnedFlag=4094;
bool IsExpCandy(ItemId id){return id>=kExpXS&&id<=kExpXL;}
bool IsFieldKey(ItemId id){return id==kAdventureJournal||id==kRepelCharm;}
u32 CandyExp(ItemId id){static const u32 amounts[]={100,800,3000,10000,30000};return IsExpCandy(id)?amounts[static_cast<u32>(id)-827]:0;}
bool Champion(){return savedata::EventTable::GetInstance().Check(EventFlag::kGameFinished);}
u32 Badges(){return savedata::Misc::GetInstance().GetBadgesCount();}
void FieldKeyData(pokemon::ItemData& item){
  item.price=0;item.overworld_pocket=4;item.is_key_item=1;item.registered_button=0;
  item.use_no_consume=1;item.overworld_function=1;item.battle_function=0;
  item.use_on_pokemon=false;item.restore_all_pp=0;
}
template<u16 Price> void CandyData(pokemon::ItemData& item){
  battle::ItemMedicine::MakeUsable(item);
  battle::ItemMedicine::LevelUp(item);
  item.overworld_pocket=1;item.price=Price;
}
bool CanCandy(const pokemon::CoreData& p){
  return p.species!=SpeciesId::kNone&&!p.is_egg&&p.experience<pokemon::Utils::GetExperienceFromLevel(p.species,p.form,100);
}
template<u32 Amount> const c16* UseCandy(pokemon::CoreData& p){
  u32 limit=pokemon::Utils::GetExperienceFromLevel(p.species,p.form,100);
  if(p.experience>=limit)return nullptr;
  p.experience+=Amount<limit-p.experience?Amount:limit-p.experience;
  return u"{pokemon} gained experience!";
}
constexpr ScriptId kStarterItemsScript = script::HackScript(91);
bool IsChecker(ItemId id) { return id >= kIVChecker && id <= kFriendshipChecker; }
bool IsFieldItem(ItemId id) {
  return (id >= kSilverBottleCap && id <= kBondCrystal) || id == kFormCrystal || id == kShimmeringCrystal;
}
void CheckerData(pokemon::ItemData& item) {
  // Borrow only the verified native Key Item pocket, not its field action.
  item.overworld_pocket = 4; // actual Key Items pocket
  item.is_key_item = 1;
  item.registered_button = 0;
  item.use_no_consume = 1;
  item.price = 0;
}
template<u16 Price> void MedicineData(pokemon::ItemData& item) {
  item.overworld_pocket = 1;
  item.price = Price;
}
void PrismData(pokemon::ItemData& item) { item.overworld_pocket=0;item.price=5000; }
SpeciesId PrismEvolution(SpeciesId species,const pokemon::EvolutionData& table) {
  // Sango's existing offline trade conversions are kept as alternatives.
  // Only ordinary/paired-trade families may use this prism without a held item.
  switch(species) {
    case SpeciesId::kKadabra: case SpeciesId::kMachoke: case SpeciesId::kGraveler:
    case SpeciesId::kHaunter: case SpeciesId::kBoldore: case SpeciesId::kGurdurr:
    case SpeciesId::kPhantump: case SpeciesId::kPumpkaboo:
    case SpeciesId::kKarrablast: case SpeciesId::kShelmet:
      return table.data[0].method!=EvolutionMethod::kNone ? table.data[0].species : SpeciesId::kNone;
    default:return SpeciesId::kNone;
  }
}
void RegisterTrainingItems() {
  struct Entry { ItemId id; const c16* name; const c16* description; ItemId icon; void (*patch)(pokemon::ItemData&); };
  static const Entry entries[] = {
    {kIVChecker,u"IV Checker",u"Checks a Pokemon's individual values.",ItemId::kTownMap,CheckerData},
    {kEVChecker,u"EV Checker",u"Checks a Pokemon's effort values.",ItemId::kTownMap,CheckerData},
    {kFriendshipChecker,u"Friendship Checker",u"Checks a Pokemon's friendship.",ItemId::kTownMap,CheckerData},
    {kBlankCap,u"Blank Bottle Cap",u"Resets one selected IV to zero.",ItemId::kHeartScale,MedicineData<2500>},
    {kBlackCap,u"Black Bottle Cap",u"Resets all six IVs to zero.",ItemId::kHeartScale,MedicineData<15000>},
    {kSilverTraining,u"Silver Training Bottle",u"Maximizes one EV within the limit.",ItemId::kProtein,MedicineData<5000>},
    {kGoldenTraining,u"Golden Training Bottle",u"Redistributes all six effort values.",ItemId::kProtein,MedicineData<20000>},
    {kBlankTraining,u"Blank Training Bottle",u"Resets one selected EV to zero.",ItemId::kProtein,MedicineData<2500>},
    {kResetMochi,u"Reset Mochi",u"Resets all six effort values.",ItemId::kHeartScale,MedicineData<5000>},
    {kNatureMint,u"Nature Mint",u"Changes a Pokemon's nature.",ItemId::kHeartScale,MedicineData<10000>},
    {kAbilityPatch,u"Ability Patch",u"Unlocks a Pokemon's Hidden Ability.",ItemId::kHeartScale,MedicineData<50000>},
    {kBondCrystal,u"Bond Crystal",u"Maximizes a Pokemon's friendship.",ItemId::kHeartScale,MedicineData<25000>},
    {kFormCrystal,u"Form Crystal",u"Changes seasonal Pokemon forms.",ItemId::kHeartScale,MedicineData<5000>},
    {kShimmeringCrystal,u"Shimmering Crystal",u"Turns one Pokemon shiny.",ItemId::kHeartScale,MedicineData<0>},
  };
  for (const auto& e : entries)
    battle::ItemExtension::AddItem({e.id,e.name,e.description,e.icon,
      e.patch,nullptr,0,CanUseSilverBottleCap,UseSilverBottleCap,nullptr,false});
  battle::ItemExtension::AddItem({kAdventureJournal,u"Adventure Journal",u"Your current main-story objective.",ItemId::kTownMap,FieldKeyData,nullptr,0,nullptr,nullptr,nullptr,false});
  battle::ItemExtension::AddItem({kRepelCharm,u"Repel Charm",u"Toggle a permanent Repel effect.",ItemId::kMaxRepel,FieldKeyData,nullptr,0,nullptr,nullptr,nullptr,false});
  battle::ItemExtension::AddItem({kExpXS,u"EXP Candy XS",u"Grants 100 experience points.",ItemId::kRareCandy,CandyData<100>,nullptr,0,CanCandy,UseCandy<100>,nullptr,false});
  battle::ItemExtension::AddItem({kExpS,u"EXP Candy S",u"Grants 800 experience points.",ItemId::kRareCandy,CandyData<800>,nullptr,0,CanCandy,UseCandy<800>,nullptr,false});
  battle::ItemExtension::AddItem({kExpM,u"EXP Candy M",u"Grants 3000 experience points.",ItemId::kRareCandy,CandyData<3000>,nullptr,0,CanCandy,UseCandy<3000>,nullptr,false});
  battle::ItemExtension::AddItem({kExpL,u"EXP Candy L",u"Grants 10000 experience points.",ItemId::kRareCandy,CandyData<10000>,nullptr,0,CanCandy,UseCandy<10000>,nullptr,false});
  battle::ItemExtension::AddItem({kExpXL,u"EXP Candy XL",u"Grants 30000 experience points.",ItemId::kRareCandy,CandyData<30000>,nullptr,0,CanCandy,UseCandy<30000>,nullptr,false});
  battle::ItemExtension::AddItem({kEvolutionPrism,u"Evolution Prism",
      u"Evolves eligible trade Pokemon.",ItemId::kHeartScale,PrismData,
      nullptr,0,nullptr,nullptr,PrismEvolution,false});
}
// Alpha Sapphire 1.4 DllBag.cro, mapped at 0x006F3000.
// The original prologues and live Bag process are checked before patching.
constexpr uptr kBagUse = 0x006F5B48;
constexpr uptr kBagClose = 0x006F5A40;
// Observed directly in Test 12.2, confirmed against the 1.4 CRO.
constexpr uptr kBagCheckReturn = 0x006F5B70;
constexpr uptr kBagRecoverReturn = 0x006F5DF8;
constexpr uptr kBagCheckImport = 0x006F3428;
constexpr uptr kBagRecoverImport = 0x006F3450;
constexpr ScriptId kSilverFieldScript = script::HackScript(90);
core::Hook<s32(uptr)> silver_bag_hook;
constexpr uptr kBagUseDispatch=0x006F4890;
core::Hook<s32(uptr)> key_dispatch_hook;
u8 pending_silver = 0; // 1 waiting for field, 2 script reserved
u32 pending_slot = 0;
u32 pending_frames = 0;
u32 field_frames = 0;
bool pending_menu_close_sent = false;
u32 bag_closed_frames = 0;
u8 synthetic_x_phase = 0;
pokemon::CoreData pending_core{};
ItemId pending_item = kSilverBottleCap;
u32 starter_poll = 0;
bool starter_reserved = false;

bool Readable(uptr address) {
  if (address == 0) return false;
  MemInfo info;
  PageInfo page;
  return R_SUCCEEDED(svcQueryMemory(&info, &page, address)) &&
      (info.perm & MEMPERM_READ) != 0;
}

// The Bag may be a child process rather than the reported main process.
// Validate the specific loaded CRO and its relocated recovery import.
bool BagModuleReady() {
  return Readable(kBagCheckImport) &&
      READ32(kBagCheckImport) == 0xE51FF004 &&
      READ32(kBagCheckImport + 4) == pokemon::address::kItemRecoverCheck &&
      Readable(kBagRecoverImport) &&
      READ32(kBagRecoverImport) == 0xE51FF004 &&
      READ32(kBagRecoverImport + 4) == pokemon::address::kItemRecover &&
      Readable(kBagCheckReturn - 4) &&
      READ32(kBagCheckReturn - 4) == 0xEBFFF62D &&
      READ32(kBagCheckReturn) == 0xE3500000 &&
      Readable(kBagRecoverReturn - 4) &&
      READ32(kBagRecoverReturn - 4) == 0xEBFFF595;
}
bool CloseSignature() {
  return Readable(kBagClose) && READ32(kBagClose) == 0xE92D4070 &&
      READ32(kBagClose + 4) == 0xE1A04000;
}
s32 SilverBagUse(uptr bag);
s32 FieldKeyDispatch(uptr bag);
bool NativeSilverReady() {
  if (!BagModuleReady() || !CloseSignature() || !Readable(kBagUse)) return false;
  if (READ32(kBagUse) == 0xE92D43F0 && READ32(kBagUse + 4) == 0xE1A06000) {
    silver_bag_hook.Install(kBagUse, SilverBagUse, /*process=*/1);
    silver_bag_hook.Enable(true);
  }
  if(Readable(kBagUseDispatch)&&READ32(kBagUseDispatch)==0xE92D43F0&&READ32(kBagUseDispatch+4)==0xE1A05000){
    key_dispatch_hook.Install(kBagUseDispatch,FieldKeyDispatch,1);key_dispatch_hook.Enable(true);
  }
  return READ32(kBagUse) == 0xE51FF004 &&
      READ32(kBagUse + 4) == reinterpret_cast<uptr>(&SilverBagUse);
}
bool SameTarget(const pokemon::CoreData& a, const pokemon::CoreData& b) {
  return a.encryption_key == b.encryption_key && a.id == b.id &&
      a.shiny_id == b.shiny_id && a.species == b.species &&
      a.iv_flags == b.iv_flags;
}
u32 SilverIV(const pokemon::CoreData& p, u32 stat) {
  switch (stat) {
    case 0: return p.iv_hp;
    case 1: return p.iv_attack;
    case 2: return p.iv_defense;
    case 3: return p.iv_special_attack;
    case 4: return p.iv_special_defense;
    case 5: return p.iv_speed;
    default: return 31;
  }
}
u32 FieldItemCount(ItemId id) {
  u32 count = 0;
  for (const auto& item : savedata::ItemManager::GetInstance().items)
    if (item.id == id) count += item.count;
  return count;
}

s32 SilverBagUse(uptr bag) {
  const uptr work = READ32(bag + 0x58);
  if (!work || !Readable(work)) return silver_bag_hook(bag);
  const ItemId item = static_cast<ItemId>(READ16(work + 0x4c));
  if (!IsFieldItem(item)) return silver_bag_hook(bag);
  const uptr input = READ32(bag + 8);
  if (pending_silver) return silver_bag_hook(bag);
  if (!input || !Readable(input) || READ8(input) != 0 || !NativeSilverReady()) {
    return silver_bag_hook(bag);
  }
  const auto* selected = reinterpret_cast<savedata::PokemonParam*>(
      READ32(work + 0x58));
  // The Bag works with party PokemonParam pointers. Refuse unidentified
  // targets instead of using a stale pointer after the Bag closes.
  auto& team = savedata::PokemonTeam::GetInstance();
  for (u32 slot = 0; slot < 6; ++slot) {
    auto* target = team.Get(slot);
    if (!target || target != selected || !target->core) continue;
    const auto before = pokemon::ReadPokemon(*target->core);
    if (before.species == SpeciesId::kNone || before.is_egg ||
        (item == kSilverBottleCap && !CanUseGoldenBottleCap(before)) ||
        FieldItemCount(item) == 0) break;
    pending_item = item;
    pending_core = before;
    pending_slot = slot;
    pending_frames = field_frames = 0;
    pending_menu_close_sent = false;
    bag_closed_frames = 0;
    synthetic_x_phase = 0;
    pending_silver = 1;
    // Clear both result halfwords as the native cancel/exit path does.
    // Never call the medicine routine, which would consume the item.
    *reinterpret_cast<volatile u16*>(input + 64) = 0;
    *reinterpret_cast<volatile u16*>(input + 66) = 0;
    return core::GameFunction<s32(uptr)>::Call(kBagClose, bag);
  }
  // Do not guess at targets or allow native recovery with no selected stat.
  return silver_bag_hook(bag);
}

s32 FieldKeyDispatch(uptr bag){
  const uptr work=READ32(bag+0x58);
  if(!work||!Readable(work))return key_dispatch_hook(bag);
  ItemId id=static_cast<ItemId>(READ16(work+0x4c));
  if(!IsFieldKey(id)||pending_silver)return key_dispatch_hook(bag);
  uptr input=READ32(bag+8);
  if(!input||!Readable(input)||READ8(input)!=0||!CloseSignature()||!FieldItemCount(id))return key_dispatch_hook(bag);
  pending_item=id;pending_slot=6;pending_frames=field_frames=0;
  pending_menu_close_sent=false;bag_closed_frames=0;synthetic_x_phase=0;pending_silver=1;
  *reinterpret_cast<volatile u16*>(input+64)=0;
  *reinterpret_cast<volatile u16*>(input+66)=0;
  return core::GameFunction<s32(uptr)>::Call(kBagClose,bag);
}
void SilverTalk(script::Context& s, const c16* text) {
  s.Talk(text, script::WindowType::kSystem, script::kPlayerObject);
}
// Compact bounded UTF-16 formatting for native system dialogs.
struct ItemText {
  c16 data[96] = {};
  u32 n = 0;
  void Add(const c16* p) { while (*p && n < 95) data[n++] = *p++; data[n]=0; }
  void Number(u32 value) {
    c16 digits[10]; u32 count=0;
    do { digits[count++]=static_cast<c16>(u'0'+value%10); value/=10; } while(value && count<10);
    while(count && n<95) data[n++]=digits[--count]; data[n]=0;
  }
  void Percent(u32 value,u32 max) {
    const u32 p=(value*10000+max/2)/max;
    Number(p/100); Add(u"."); if(p%100<10) Add(u"0"); Number(p%100); Add(u"%");
  }
};
const c16* const kTrainingStats[]={u"HP",u"Attack",u"Defense",u"Sp. Atk",u"Sp. Def",u"Speed"};
const c16* const kNatures[]={u"Hardy",u"Lonely",u"Brave",u"Adamant",u"Naughty",
  u"Bold",u"Docile",u"Relaxed",u"Impish",u"Lax",u"Timid",u"Hasty",u"Serious",
  u"Jolly",u"Naive",u"Modest",u"Mild",u"Quiet",u"Bashful",u"Rash",u"Calm",
  u"Gentle",u"Sassy",u"Careful",u"Quirky",u"Cancel"};
u32 TrainingEV(const pokemon::CoreData& p,u32 stat) {
  switch(stat) {
    case 0:return p.ev_hp; case 1:return p.ev_attack; case 2:return p.ev_defense;
    case 3:return p.ev_special_attack; case 4:return p.ev_special_defense;
    default:return p.ev_speed;
  }
}
void SetTrainingEV(pokemon::CoreData& p,u32 stat,u32 value) {
  switch(stat) {
    case 0:p.ev_hp=value;break;case 1:p.ev_attack=value;break;case 2:p.ev_defense=value;break;
    case 3:p.ev_special_attack=value;break;case 4:p.ev_special_defense=value;break;
    case 5:p.ev_speed=value;break;
  }
}
void SetTrainingIV(pokemon::CoreData& p,u32 stat,u32 value) {
  switch(stat) {
    case 0:p.iv_hp=value;break;case 1:p.iv_attack=value;break;case 2:p.iv_defense=value;break;
    case 3:p.iv_special_attack=value;break;case 4:p.iv_special_defense=value;break;
    case 5:p.iv_speed=value;break;
  }
}
// PK6 current-handler byte at 0x93. OT friendship at 0xCA; HT at 0xA2.
u32 CurrentFriendship(const pokemon::CoreData& p) {
  return p.__0 == 0 ? p.training_friendship : p.__2;
}
void SetCurrentFriendship(pokemon::CoreData& p,u8 value) {
  if(p.__0 == 0) p.training_friendship=value; else p.__2=value;
}
bool TrainingConfirm(script::Context& s,const c16* prompt) {
  s.ShowMessage(prompt,script::WindowType::kSystem,script::kPlayerObject);
  bool yes=s.AskYesNo(false); s.CloseMessage(); return yes;
}
s32 TrainingStatChoice(script::Context& s,const u32* values,u32 max,bool editor=false) {
  ItemText labels[6]; const c16* options[8]={};
  for(u32 i=0;i<6;++i) {
    labels[i].Add(kTrainingStats[i]); labels[i].Add(u" ("); labels[i].Number(values[i]);
    labels[i].Add(u"/"); labels[i].Number(max); labels[i].Add(u")"); options[i]=labels[i].data;
  }
  options[6]=editor?u"Apply changes":u"Cancel";options[7]=u"Cancel";
  s.Wait(15);return s.Choose(options,editor?8:7,true);
}
s32 ChooseEVValue(script::Context& s,u32 max) {
  static const c16* const digits[]={u"0",u"1",u"2",u"3",u"4",u"5",u"6",u"7",u"8",u"9",u"Cancel"};
  ItemText msg;msg.Add(u"Maximum allowed: ");msg.Number(max);
  msg.Add(u"\nChoose an EV value.");SilverTalk(s,msg.data);s.Wait(15);
  s32 a=s.Choose({u"0",u"100",u"200",u"Maximum",u"Cancel"},true);
  if(a<0||a==4)return -1;if(a==3)return max;
  SilverTalk(s,u"Choose the tens digit.");s.Wait(15);s32 b=s.Choose(digits,11,true);
  if(b<0||b>9)return -1;
  SilverTalk(s,u"Choose the ones digit.");s.Wait(15);s32 d=s.Choose(digits,11,true);
  if(d<0||d>9)return -1;
  s32 v=a*100+b*10+d;
  if(static_cast<u32>(v)>max){SilverTalk(s,u"That exceeds the EV limit.");return -1;}
  return v;
}
void ShowChecker(script::Context& s,ItemId item,const pokemon::CoreData& p) {
  if(item==kFriendshipChecker) {
    ItemText text;text.Add(u"Friendship: ");text.Number(CurrentFriendship(p));
    text.Add(u"/255\n");text.Percent(CurrentFriendship(p),255);SilverTalk(s,text.data);return;
  }
  bool iv=item==kIVChecker;u32 total=0,perfect=0;
  for(u32 i=0;i<6;i+=2) {
    ItemText text;
    for(u32 j=i;j<i+2;++j) {
      u32 value=iv?SilverIV(p,j):TrainingEV(p,j);
      total+=value;if(value==(iv?31u:252u))++perfect;
      if(j!=i)text.Add(u"\n");text.Add(kTrainingStats[j]);text.Add(u": ");
      text.Number(value);text.Add(iv?u"/31":u"/252");
    }
    SilverTalk(s,text.data);s.Wait(15);
  }
  ItemText text;text.Add(iv?u"IV total: ":u"EV total: ");text.Number(total);
  text.Add(iv?u"/186\nPerfection: ":u"/510\nTraining: ");
  text.Percent(total,iv?186:510);SilverTalk(s,text.data);s.Wait(15);
  ItemText extra;
  if(iv){extra.Add(u"Perfect stats: ");extra.Number(perfect);extra.Add(u"/6");}
  else{extra.Add(u"EV capacity remaining: ");extra.Number(total<510?510-total:0);}
  SilverTalk(s,extra.data);
}
void OtherFieldItem(script::Context& s,ItemId item,u32 slot,const pokemon::CoreData& before) {
  if(!s.HasItem(item))return;
  if(IsChecker(item)){ShowChecker(s,item,before);return;}
  u32 iv[6],ev[6];u32 total=0;
  for(u32 i=0;i<6;++i){iv[i]=SilverIV(before,i);ev[i]=TrainingEV(before,i);total+=ev[i];}
  if(total>510){SilverTalk(s,u"Invalid EV spread. No item was used.");return;}
  u32 nature=static_cast<u32>(before.nature);
  u32 friendship=CurrentFriendship(before);
  bool patch=false, make_shiny=false;
  u32 form=static_cast<u32>(before.form);
  if(item==kBlankCap||item==kSilverTraining||item==kBlankTraining) {
    bool is_iv=item==kBlankCap;
    SilverTalk(s,is_iv?u"Which IV should I reset?":u"Which EV should I change?");
    s32 stat=TrainingStatChoice(s,is_iv?iv:ev,is_iv?31:252);
    if(stat<0||stat>=6)return;
    if(is_iv)iv[stat]=0;
    else if(item==kBlankTraining)ev[stat]=0;
    else {u32 max=510-total+ev[stat];ev[stat]=max<252?max:252;}
  } else if(item==kBlackCap) {for(auto& v:iv)v=0;}
  else if(item==kResetMochi){for(auto& v:ev)v=0;}
  else if(item==kGoldenTraining){
    while(true){
      total=0;for(auto v:ev)total+=v;
      ItemText msg;msg.Add(u"EV allocation: ");msg.Number(total);msg.Add(u"/510\nSelect a stat or Apply.");SilverTalk(s,msg.data);
      s32 stat=TrainingStatChoice(s,ev,252,true);
      if(stat<0||stat==7)return;if(stat==6)break;
      u32 limit=510-total+ev[stat];if(limit>252)limit=252;
      s32 value=ChooseEVValue(s,limit);if(value>=0)ev[stat]=static_cast<u32>(value);
    }
  } else if(item==kNatureMint){
    SilverTalk(s,u"Choose the new nature.");s.Wait(15);
    s32 v=s.Choose(kNatures,26,true);if(v<0||v>=25)return;nature=v;
  } else if(item==kAbilityPatch){
    const auto& data=pokemon::SpeciesData::GetInstance(before.species,before.form);
    if(data.ability[2]==AbilityId::kNone||data.ability[2]==data.ability[0]||
       data.ability[2]==data.ability[1]||before.ability==data.ability[2]){
       SilverTalk(s,u"No different Hidden Ability is available.");return;}
    patch=true;
  } else if(item==kBondCrystal)friendship=255;
  else if(item==kFormCrystal) {
    if(before.species!=SpeciesId::kDeerling && before.species!=SpeciesId::kSawsbuck){
      SilverTalk(s,u"This Pokemon cannot use the crystal.");return;
    }
    const auto& data=pokemon::SpeciesData::GetInstance(before.species);
    if(data.form_count<4 || form>=4){SilverTalk(s,u"Seasonal forms are not available.");return;}
    SilverTalk(s,u"Choose a seasonal form.");s.Wait(15);
    s32 v=s.Choose({u"Spring",u"Summer",u"Autumn",u"Winter",u"Cancel"},true);
    if(v<0||v>=4)return;form=static_cast<u32>(v);
  } else if(item==kShimmeringCrystal) {
    if(pokemon::Utils::IsShiny(before.id,before.shiny_id)){
      SilverTalk(s,u"This Pokemon is already shiny.");return;
    }
    make_shiny=true;
  } else return;
  bool changed=patch||make_shiny||form!=static_cast<u32>(before.form)||nature!=static_cast<u32>(before.nature)||friendship!=CurrentFriendship(before);
  total=0;for(u32 i=0;i<6;++i){
    changed|=iv[i]!=SilverIV(before,i)||ev[i]!=TrainingEV(before,i);
    if(iv[i]>31||ev[i]>252)return;total+=ev[i];
  }
  if(total>510)return;
  if(!changed){SilverTalk(s,u"No change needed. Keep your item!");return;}
  if(!TrainingConfirm(s,make_shiny?u"Make this Pokemon shiny? Use one crystal?":u"Apply these changes and use one item?"))return;
  auto* target=savedata::PokemonTeam::GetInstance().Get(slot);
  if(!target||!target->core)return;
  auto current=pokemon::ReadPokemon(*target->core);
  if(!SameTarget(before,current)||before.nature!=current.nature||
     before.ability!=current.ability||before.form!=current.form||CurrentFriendship(before)!=CurrentFriendship(current))return;
  for(u32 i=0;i<6;++i)if(TrainingEV(before,i)!=TrainingEV(current,i))return;
  u32 count=s.CountItem(item);if(!count)return;s.TakeItem(item,1);
  u32 remaining=s.CountItem(item);
  if(remaining!=count-1){if(remaining<count)s.GiveItem(item,count-remaining);return;}
  {
    pokemon::EditPokemon edit(*target);
    for(u32 i=0;i<6;++i){SetTrainingIV(*edit,i,iv[i]);SetTrainingEV(*edit,i,ev[i]);}
    edit->nature=static_cast<Nature>(nature);
    SetCurrentFriendship(*edit,static_cast<u8>(friendship));
    if(patch)pokemon::SetAbilitySlot(*edit,2);
    if(form!=static_cast<u32>(before.form)){
      edit->form=static_cast<FormId>(form);pokemon::AdjustAbilityToSpecies(*edit);
    }
    if(make_shiny){
      // Set a genuine Gen VI shiny PID with low three bits clear as well.
      // Avoid the plugin's synthetic sentinel PID for an owned Pokemon.
      const u16 low=static_cast<u16>(edit->shiny_id)&0xFFF8;
      const u16 high=static_cast<u16>(edit->id)^static_cast<u16>(edit->id>>16)^low;
      edit->shiny_id=(static_cast<u32>(high)<<16)|low;
      if(edit->shiny_id==pokemon::Shiny::kForcedShiny||edit->shiny_id==pokemon::Shiny::kForcedNormal)edit->shiny_id^=0x00080008;
    }
  }
  SilverTalk(s,u"All done! Your Pokemon has been updated.");
}
// Relocate only known custom items, in the idle field script, using the
// save segment's documented physical pocket arrays. No move if full.
using BagSlot=savedata::ItemManager::ItemSlot;
u32 DesiredPocket(ItemId id) {
  if(IsChecker(id)||IsFieldKey(id))return 4;
  if(id==kEvolutionPrism)return 0;
  if(id==kGoldenBottleCap || IsFieldItem(id)||IsExpCandy(id))return 1;
  return 99;
}
BagSlot* PocketStart(savedata::ItemManager& bag,u32 pocket,u32& count) {
  switch(pocket){
    case 0:count=bag.kMaxNormalItems;return bag.GetNormalItems();
    case 1:count=bag.kMaxMedicine;return bag.GetMedicine();
    case 2:count=bag.kMaxTMsHMs;return bag.GetTMsHMs();
    case 3:count=bag.kMaxBerries;return bag.GetBerries();
    case 4:count=bag.kMaxKeyItems;return bag.GetKeyItems();
    default:count=0;return nullptr;
  }
}
bool PocketMigrationNeeded() {
  auto& bag=savedata::ItemManager::GetInstance();
  for(u32 p=0;p<5;++p){
    u32 n=0;auto* src=PocketStart(bag,p,n);
    for(u32 i=0;i<n;++i){
      if(!src[i].count)continue;
      u32 dest=DesiredPocket(src[i].id);if(dest>=5||dest==p)continue;
      u32 dn=0;auto* d=PocketStart(bag,dest,dn);
      for(u32 j=0;j<dn;++j)
        if((d[j].id==ItemId::kNone && d[j].count==0)||
           (d[j].id==src[i].id && d[j].count<=999-src[i].count))return true;
    }
  }return false;
}
void MigrateCustomPockets() {
  auto& bag=savedata::ItemManager::GetInstance();
  for(u32 p=0;p<5;++p){
    u32 n=0;auto* src=PocketStart(bag,p,n);
    for(u32 i=0;i<n;){
      if(!src[i].count){++i;continue;}
      u32 dest=DesiredPocket(src[i].id);if(dest>=5||dest==p){++i;continue;}
      u32 dn=0;auto* d=PocketStart(bag,dest,dn);BagSlot* target=nullptr;
      for(u32 j=0;j<dn;++j)
        if(d[j].id==src[i].id && d[j].count<=999-src[i].count){target=&d[j];break;}
      if(!target)for(u32 j=0;j<dn;++j)
        if(d[j].id==ItemId::kNone && d[j].count==0){target=&d[j];break;}
      if(!target){++i;continue;}
      if(target->id==src[i].id)target->count+=src[i].count;else *target=src[i];
      // Preserve the relative order and compact only the source pocket.
      for(u32 j=i;j+1<n;++j)src[j]=src[j+1];
      src[n-1]={ItemId::kNone,0};
    }
  }
}
void GiveStarterCheckers(script::Context& s) {
  starter_reserved=false;
  MigrateCustomPockets();
  for(ItemId item:{kIVChecker,kEVChecker,kFriendshipChecker,kAdventureJournal})
    if(!FieldItemCount(item)&&s.CanGiveItem(item,1))s.GiveItem(item,1);
  if(Champion()&&!FieldItemCount(kRepelCharm)&&s.CanGiveItem(kRepelCharm,1)){
    if(s.GiveItem(kRepelCharm,1))s.SetHackFlag(kRepelOwnedFlag);
  }
  MigrateCustomPockets();
}
void TryStarterCheckers() {
  if(starter_reserved||++starter_poll<60)return;starter_poll=0;
  if(READ32(sys::address::kGameManager)==0||BagModuleReady()||
     !core::ProcessManager::IsOverworldActive()||core::ProcessManager::IsBattleActive())return;
  auto* handle=core::ProcessManager::GetInstance().handle_;
  if(!handle||handle->child_||handle->state_!=core::ProcessState::kRunning)return;
  auto* engine=script::Engine::GetInstance();
  if(!engine||engine->IsScriptRunning())return;
  if(FieldItemCount(kIVChecker)&&FieldItemCount(kEVChecker)&&FieldItemCount(kFriendshipChecker)&&FieldItemCount(kAdventureJournal)&&(!Champion()||FieldItemCount(kRepelCharm))&&!PocketMigrationNeeded())return;
  starter_reserved=engine->ReserveScript(kStarterItemsScript);
}
void ShowJournal(script::Context& s){
  if(Champion()){
    if(s.GetFlag(2729))SilverTalk(s,u"Main story complete. Enjoy Hoenn!");
    else SilverTalk(s,u"Return to Littleroot Town. Speak\nwith your family about your next step.");
    return;
  }
  const u32 badges=Badges();
  if(badges==0){
    if(s.GetPartyCount()==0){SilverTalk(s,u"Leave Littleroot and follow Route 101.\nHelp Professor Birch.");return;}
    if(!s.GetFlag(EventFlag::kRoute103Unlocked)){SilverTalk(s,u"Go north through Oldale to Route 103.\nMeet your rival.");return;}
    if(!s.GetFlag(EventFlag::kRoute102Unlocked)){SilverTalk(s,u"Return to Professor Birch in Littleroot.");return;}
    SilverTalk(s,u"Head west from Oldale, through Petalburg\nand the woods to Rustboro Gym.");return;
  }
  if(badges==1){
    if(!s.GetFlag(2809)){SilverTalk(s,u"Head east of Rustboro on Route 116.\nInvestigate Rusturf Tunnel.");return;}
    if(!s.GetFlag(2760)){SilverTalk(s,u"Check in at Devon in Rustboro.\nThen find Mr. Briney on Route 104.");return;}
    SilverTalk(s,u"Visit the Gym in Dewford Town.");return;
  }
  if(badges==2){SilverTalk(s,u"Check your delivery in Dewford, then\ntravel to Slateport and north to Mauville.");return;}
  if(badges==3){SilverTalk(s,u"Travel north from Mauville via Routes\n111 and 112 toward Mt. Chimney.");return;}
  if(badges==4){SilverTalk(s,u"Return to Petalburg City and challenge\nthe Gym.");return;}
  if(badges==5){SilverTalk(s,u"Surf east of Mauville. Follow Route 119\ntoward Fortree and its Gym.");return;}
  if(badges==6){
    if(!s.GetFlag(2770)){SilverTalk(s,u"Head southeast from Fortree, following\nRoutes 120 and 121 to Lilycove.");return;}
    if(!s.GetFlag(2983)){SilverTalk(s,u"Investigate Mt. Pyre and the situation\naround Lilycove City.");return;}
    SilverTalk(s,u"Continue the current events near Lilycove.\nThen travel east to Mossdeep Gym.");return;
  }
  if(badges==7){
    if(!s.GetFlag(301)){SilverTalk(s,u"Explore the sea routes from Mossdeep.\nFollow the current story toward Sootopolis.");return;}
    SilverTalk(s,u"Return to Sootopolis and challenge the Gym.");return;
  }
  SilverTalk(s,u"Travel to Ever Grande City and through\nVictory Road to the Pokemon League.");
}
void ToggleRepelCharm(script::Context& s){
  if(!Champion()||!savedata::HackSave::IsAvailable()||savedata::HackSave::IsFromOtherHack()){
    SilverTalk(s,u"The charm is not available yet.");return;
  }
  bool active=s.GetHackFlag(kRepelEnabledFlag);
  if(!TrainingConfirm(s,active?u"Turn the Repel Charm off?":u"Turn the Repel Charm on?"))return;
  s.SetHackFlag(kRepelEnabledFlag);
  if(active){s.ResetHackFlag(kRepelEnabledFlag);auto& repel=savedata::Repel::GetInstance();repel.spray_count=0;repel.spray_id=0;}
  SilverTalk(s,active?u"The Repel Charm is off.":u"The Repel Charm is on.");
}
void UpdateRepelCharm(){
  if(READ32(sys::address::kGameManager)==0||BagModuleReady()||!core::ProcessManager::IsOverworldActive()||core::ProcessManager::IsBattleActive())return;
  if(!savedata::HackSave::IsAvailable()||savedata::HackSave::IsFromOtherHack()||!savedata::HackSave::GetFlag(kRepelEnabledFlag)||!Champion()||!FieldItemCount(kRepelCharm))return;
  auto& repel=savedata::Repel::GetInstance();
  repel.spray_id=static_cast<u16>(ItemId::kMaxRepel);repel.spray_count=250;
}
void SilverFieldMenu(script::Context& s) {
  if (pending_silver != 2) return;
  const u32 slot = pending_slot;
  const auto before = pending_core;
  const ItemId item = pending_item;
  pending_silver = 0;
  if(item==kAdventureJournal){if(FieldItemCount(item))ShowJournal(s);return;}
  if(item==kRepelCharm){if(FieldItemCount(item))ToggleRepelCharm(s);return;}
  auto* target = savedata::PokemonTeam::GetInstance().Get(slot);
  if (!target || !target->core ||
      !SameTarget(before, pokemon::ReadPokemon(*target->core)) ||
      before.species == SpeciesId::kNone || before.is_egg || !s.HasItem(item) ||
      (item == kSilverBottleCap && !CanUseGoldenBottleCap(before))) {
    SilverTalk(s, u"This item could not be used.");
    return;
  }
  if (item != kSilverBottleCap) { OtherFieldItem(s,item,slot,before); return; }
  static const c16* const names[] = {
      u"HP", u"Attack", u"Defense", u"Sp. Atk", u"Sp. Def", u"Speed"
  };
  c16 labels[6][24] = {};
  const c16* choices[7] = {};
  for (u32 i = 0; i < 6; ++i) {
    const u32 iv = SilverIV(before, i);
    u32 n = 0;
    for (const c16* ch = names[i]; *ch; ++ch) labels[i][n++] = *ch;
    labels[i][n++] = u' ';
    labels[i][n++] = u'(';
    if (iv >= 10) labels[i][n++] = static_cast<c16>(u'0' + iv / 10);
    labels[i][n++] = static_cast<c16>(u'0' + iv % 10);
    labels[i][n++] = u'/';
    labels[i][n++] = u'3';
    labels[i][n++] = u'1';
    labels[i][n++] = u')';
    choices[i] = labels[i];
  }
  choices[6] = u"Cancel";
  SilverTalk(s, u"Which IV should I maximize?");
  s.Wait(15);
  const s32 choice = s.Choose(choices, 7, true);
  if (choice < 0 || choice >= 6) return;
  const u32 stat = static_cast<u32>(choice);
  if (SilverIV(before, stat) == 31) {
    SilverTalk(s, u"That IV is already perfect. Keep your cap!");
    return;
  }
  s.ShowMessage(u"Use one Silver Bottle Cap on this stat?",
                script::WindowType::kSystem, script::kPlayerObject);
  const bool confirmed = s.AskYesNo(false);
  s.CloseMessage();
  if (!confirmed) return;
  target = savedata::PokemonTeam::GetInstance().Get(slot);
  if (!target || !target->core ||
      !SameTarget(before, pokemon::ReadPokemon(*target->core))) {
    SilverTalk(s, u"The Pokemon has changed. Please try again.");
    return;
  }
  const u32 count = s.CountItem(kSilverBottleCap);
  if (!count) return;
  s.TakeItem(kSilverBottleCap, 1);
  const u32 remaining = s.CountItem(kSilverBottleCap);
  if (remaining != count - 1) {
    if (remaining < count) s.GiveItem(kSilverBottleCap, count - remaining);
    SilverTalk(s, u"I could not use the cap. Check your Bag.");
    return;
  }
  {
    pokemon::EditPokemon edit(*target);
    switch (stat) {
      case 0: edit->iv_hp = 31; break;
      case 1: edit->iv_attack = 31; break;
      case 2: edit->iv_defense = 31; break;
      case 3: edit->iv_special_attack = 31; break;
      case 4: edit->iv_special_defense = 31; break;
      case 5: edit->iv_speed = 31; break;
    }
  }
  SilverTalk(s, u"All done! That IV is now 31.");
}
#endif
 } // namespace

// If the frame hook did not run during Bag startup, the observed actual
// check can install the handler for the NEXT attempt. Never turn this
// check into success: the current call is already inside native recovery.
bool AnastasiaSilverPreview(const pokemon::CoreData& p, uptr caller) {
  (void)p;
#ifdef GAME_ORAS
  if (caller == kBagCheckReturn && !pending_silver) NativeSilverReady();
#else
  (void)caller;
#endif
  return false;
}

// One logical X press, exposed across the existing input hooks rather
// than requiring a particular caller address. Never inject into Sango's
// custom input channel, the Bag, or the actual IV selection script.
u32 AnastasiaSyntheticButtons(u8 channel, u32 kind) {
#ifdef GAME_ORAS
  if (pending_silver != 1 || channel == sys::Device::kCustomChannel ||
      synthetic_x_phase == 0) return 0;
  const bool active = (kind == 1 && synthetic_x_phase <= 3) ||
      ((kind == 0 || kind == 2 || kind == 3 || kind == 4) &&
       synthetic_x_phase <= 2) ||
      ((kind == 5 || kind == 6) && synthetic_x_phase == 4);
  if (!active) return 0;
  return static_cast<u32>(Key::kX);
#else
  (void)channel; (void)kind;
  return 0;
#endif
}

// A real B/X press is also a valid manual close. If the player already
// dismissed the menu during our delay, do not send an extra X afterward.
void AnastasiaObserveCloseInput(uptr caller, u32 key, u8 channel,
                                u32 kind, bool pressed) {
#ifdef GAME_ORAS
  if (pending_silver != 1 || !pressed || (key & 0x60) == 0 ||
      channel == sys::Device::kCustomChannel || bag_closed_frames == 0 ||
      pending_menu_close_sent) return;
  pending_menu_close_sent = true;
  synthetic_x_phase = 0;
  (void)caller; (void)kind;
#else
  (void)caller; (void)key; (void)channel; (void)kind; (void)pressed;
#endif
}

void UpdateHack() {
#ifdef GAME_ORAS
  // Install BEFORE the medicine function is entered. Do not depend on
  // the process manager identifying Bag as the top-level process.
  if (!pending_silver) {
    synthetic_x_phase = 0;
    NativeSilverReady();
    TryStarterCheckers();
    UpdateRepelCharm();
    return;
  }
  if (++pending_frames > 600) {
    pending_silver = 0;
    synthetic_x_phase = 0;
    return;
  }
  if (pending_silver != 1) {
    synthetic_x_phase = 0;
    return;
  }
  // The Bag's module shares the field CRO region. Wait for its verified
  // signature to disappear, then give the parent X menu time to settle.
  // Do this BEFORE reserving the script: the overworld process can already
  // be active while the parent menu is still displayed.
  if (READ32(sys::address::kGameManager) == 0 || BagModuleReady() ||
      core::ProcessManager::IsBattleActive()) {
    synthetic_x_phase = 0;
    bag_closed_frames = 0;
    field_frames = 0;
    return;
  }
  ++bag_closed_frames;
  if (!pending_menu_close_sent) {
    if (bag_closed_frames < 30) return;
    pending_menu_close_sent = true;
    synthetic_x_phase = 1;
    return;
  }
  if (synthetic_x_phase != 0) {
    if (++synthetic_x_phase <= 4) return;
    synthetic_x_phase = 0;
  }
  if (READ32(sys::address::kGameManager) == 0 ||
      !core::ProcessManager::IsOverworldActive()) {
    field_frames = 0;
    return;
  }
  auto* handle = core::ProcessManager::GetInstance().handle_;
  if (!handle || handle->child_ != nullptr || handle->state_ != core::ProcessState::kRunning) {
    field_frames = 0;
    return;
  }
  auto* engine = script::Engine::GetInstance();
  if (!engine || engine->IsScriptRunning()) {
    field_frames = 0;
    return;
  }
  if (++field_frames < 15) return;
  if (engine->ReserveScript(kSilverFieldScript)) {
    pending_silver = 2;
  }
#endif
}

namespace {
constexpr ScriptId kZinniaDebugScript = static_cast<ScriptId>(33990);
const c16* const kDebugSpecies[] = {
    u"Bulbasaur",
    u"Ivysaur",
    u"Venusaur",
    u"Charmander",
    u"Charmeleon",
    u"Charizard",
    u"Squirtle",
    u"Wartortle",
    u"Blastoise",
    u"Caterpie",
    u"Metapod",
    u"Butterfree",
    u"Weedle",
    u"Kakuna",
    u"Beedrill",
    u"Pidgey",
    u"Pidgeotto",
    u"Pidgeot",
    u"Rattata",
    u"Raticate",
    u"Spearow",
    u"Fearow",
    u"Ekans",
    u"Arbok",
    u"Pikachu",
    u"Raichu",
    u"Sandshrew",
    u"Sandslash",
    u"Nidoran F",
    u"Nidorina",
    u"Nidoqueen",
    u"Nidoran M",
    u"Nidorino",
    u"Nidoking",
    u"Clefairy",
    u"Clefable",
    u"Vulpix",
    u"Ninetales",
    u"Jigglypuff",
    u"Wigglytuff",
    u"Zubat",
    u"Golbat",
    u"Oddish",
    u"Gloom",
    u"Vileplume",
    u"Paras",
    u"Parasect",
    u"Venonat",
    u"Venomoth",
    u"Diglett",
    u"Dugtrio",
    u"Meowth",
    u"Persian",
    u"Psyduck",
    u"Golduck",
    u"Mankey",
    u"Primeape",
    u"Growlithe",
    u"Arcanine",
    u"Poliwag",
    u"Poliwhirl",
    u"Poliwrath",
    u"Abra",
    u"Kadabra",
    u"Alakazam",
    u"Machop",
    u"Machoke",
    u"Machamp",
    u"Bellsprout",
    u"Weepinbell",
    u"Victreebel",
    u"Tentacool",
    u"Tentacruel",
    u"Geodude",
    u"Graveler",
    u"Golem",
    u"Ponyta",
    u"Rapidash",
    u"Slowpoke",
    u"Slowbro",
    u"Magnemite",
    u"Magneton",
    u"Farfetch'd",
    u"Doduo",
    u"Dodrio",
    u"Seel",
    u"Dewgong",
    u"Grimer",
    u"Muk",
    u"Shellder",
    u"Cloyster",
    u"Gastly",
    u"Haunter",
    u"Gengar",
    u"Onix",
    u"Drowzee",
    u"Hypno",
    u"Krabby",
    u"Kingler",
    u"Voltorb",
    u"Electrode",
    u"Exeggcute",
    u"Exeggutor",
    u"Cubone",
    u"Marowak",
    u"Hitmonlee",
    u"Hitmonchan",
    u"Lickitung",
    u"Koffing",
    u"Weezing",
    u"Rhyhorn",
    u"Rhydon",
    u"Chansey",
    u"Tangela",
    u"Kangaskhan",
    u"Horsea",
    u"Seadra",
    u"Goldeen",
    u"Seaking",
    u"Staryu",
    u"Starmie",
    u"Mr. Mime",
    u"Scyther",
    u"Jynx",
    u"Electabuzz",
    u"Magmar",
    u"Pinsir",
    u"Tauros",
    u"Magikarp",
    u"Gyarados",
    u"Lapras",
    u"Ditto",
    u"Eevee",
    u"Vaporeon",
    u"Jolteon",
    u"Flareon",
    u"Porygon",
    u"Omanyte",
    u"Omastar",
    u"Kabuto",
    u"Kabutops",
    u"Aerodactyl",
    u"Snorlax",
    u"Articuno",
    u"Zapdos",
    u"Moltres",
    u"Dratini",
    u"Dragonair",
    u"Dragonite",
    u"Mewtwo",
    u"Mew",
    u"Chikorita",
    u"Bayleef",
    u"Meganium",
    u"Cyndaquil",
    u"Quilava",
    u"Typhlosion",
    u"Totodile",
    u"Croconaw",
    u"Feraligrator",
    u"Sentret",
    u"Furret",
    u"Hoothoot",
    u"Noctowl",
    u"Ledyba",
    u"Ledian",
    u"Spinarak",
    u"Ariados",
    u"Crobat",
    u"Chinchou",
    u"Lanturn",
    u"Pichu",
    u"Cleffa",
    u"Igglybuff",
    u"Togepi",
    u"Togetic",
    u"Natu",
    u"Xatu",
    u"Mareep",
    u"Flaaffy",
    u"Ampharos",
    u"Bellossom",
    u"Marill",
    u"Azumarill",
    u"Sudowoodo",
    u"Politoed",
    u"Hoppip",
    u"Skiploom",
    u"Jumpluff",
    u"Aipom",
    u"Sunkern",
    u"Sunflora",
    u"Yanma",
    u"Wooper",
    u"Quagsire",
    u"Espeon",
    u"Umbreon",
    u"Murkrow",
    u"Slowking",
    u"Misdreavus",
    u"Unown",
    u"Wobbuffet",
    u"Girafarig",
    u"Pineco",
    u"Forretress",
    u"Dunsparce",
    u"Gligar",
    u"Steelix",
    u"Snubbull",
    u"Granbull",
    u"Qwilfish",
    u"Scizor",
    u"Shuckle",
    u"Heracross",
    u"Sneasel",
    u"Teddiursa",
    u"Ursaring",
    u"Slugma",
    u"Magcargo",
    u"Swinub",
    u"Piloswine",
    u"Corsola",
    u"Remoraid",
    u"Octillery",
    u"Delibird",
    u"Mantine",
    u"Skarmory",
    u"Houndour",
    u"Houndoom",
    u"Kingdra",
    u"Phanpy",
    u"Donphan",
    u"Porygon2",
    u"Stantler",
    u"Smeargle",
    u"Tyrogue",
    u"Hitmontop",
    u"Smoochum",
    u"Elekid",
    u"Magby",
    u"Miltank",
    u"Blissey",
    u"Raikou",
    u"Entei",
    u"Suicune",
    u"Larvitar",
    u"Pupitar",
    u"Tyranitar",
    u"Lugia",
    u"Ho-Oh",
    u"Celebi",
    u"Treecko",
    u"Grovyle",
    u"Sceptile",
    u"Torchic",
    u"Combusken",
    u"Blaziken",
    u"Mudkip",
    u"Marshtomp",
    u"Swampert",
    u"Poochyena",
    u"Mightyena",
    u"Zigzagoon",
    u"Linoone",
    u"Wurmple",
    u"Silcoon",
    u"Beautifly",
    u"Cascoon",
    u"Dustox",
    u"Lotad",
    u"Lombre",
    u"Ludicolo",
    u"Seedot",
    u"Nuzleaf",
    u"Shiftry",
    u"Taillow",
    u"Swellow",
    u"Wingull",
    u"Pelipper",
    u"Ralts",
    u"Kirlia",
    u"Gardevoir",
    u"Surskit",
    u"Masquerain",
    u"Shroomish",
    u"Breloom",
    u"Slakoth",
    u"Vigoroth",
    u"Slaking",
    u"Nincada",
    u"Ninjask",
    u"Shedinja",
    u"Whismur",
    u"Loudred",
    u"Exploud",
    u"Makuhita",
    u"Hariyama",
    u"Azurill",
    u"Nosepass",
    u"Skitty",
    u"Delcatty",
    u"Sableye",
    u"Mawile",
    u"Aron",
    u"Lairon",
    u"Aggron",
    u"Meditite",
    u"Medicham",
    u"Electrike",
    u"Manectric",
    u"Plusle",
    u"Minun",
    u"Volbeat",
    u"Illumise",
    u"Roselia",
    u"Gulpin",
    u"Swalot",
    u"Carvanha",
    u"Sharpedo",
    u"Wailmer",
    u"Wailord",
    u"Numel",
    u"Camerupt",
    u"Torkoal",
    u"Spoink",
    u"Grumpig",
    u"Spinda",
    u"Trapinch",
    u"Vibrava",
    u"Flygon",
    u"Cacnea",
    u"Cacturne",
    u"Swablu",
    u"Altaria",
    u"Zangoose",
    u"Seviper",
    u"Lunatone",
    u"Solrock",
    u"Barboach",
    u"Whiscash",
    u"Corphish",
    u"Crawdaunt",
    u"Baltoy",
    u"Claydol",
    u"Lileep",
    u"Cradily",
    u"Anorith",
    u"Armaldo",
    u"Feebas",
    u"Milotic",
    u"Castform",
    u"Kecleon",
    u"Shuppet",
    u"Banette",
    u"Duskull",
    u"Dusclops",
    u"Tropius",
    u"Chimecho",
    u"Absol",
    u"Wynaut",
    u"Snorunt",
    u"Glalie",
    u"Spheal",
    u"Sealeo",
    u"Walrein",
    u"Clamperl",
    u"Huntail",
    u"Gorebyss",
    u"Relicanth",
    u"Luvdisc",
    u"Bagon",
    u"Shelgon",
    u"Salamence",
    u"Beldum",
    u"Metang",
    u"Metagross",
    u"Regirock",
    u"Regice",
    u"Registeel",
    u"Latias",
    u"Latios",
    u"Kyogre",
    u"Groudon",
    u"Rayquaza",
    u"Jirachi",
    u"Deoxys",
    u"Turtwig",
    u"Grotle",
    u"Torterra",
    u"Chimchar",
    u"Monferno",
    u"Infernape",
    u"Piplup",
    u"Prinplup",
    u"Empoleon",
    u"Starly",
    u"Staravia",
    u"Staraptor",
    u"Bidoof",
    u"Bibarel",
    u"Kricketot",
    u"Kricketune",
    u"Shinx",
    u"Luxio",
    u"Luxray",
    u"Budew",
    u"Roserade",
    u"Cranidos",
    u"Rampardos",
    u"Shieldon",
    u"Bastiodon",
    u"Burmy",
    u"Wormadam",
    u"Mothim",
    u"Combee",
    u"Vespiquen",
    u"Pachirisu",
    u"Buizel",
    u"Floatzel",
    u"Cherubi",
    u"Cherrim",
    u"Shellos",
    u"Gastrodon",
    u"Ambipom",
    u"Drifloon",
    u"Drifblim",
    u"Buneary",
    u"Lopunny",
    u"Mismagius",
    u"Honchkrow",
    u"Glameow",
    u"Purugly",
    u"Chingling",
    u"Stunky",
    u"Skuntank",
    u"Bronzor",
    u"Bronzong",
    u"Bonsly",
    u"Mime Jr.",
    u"Happiny",
    u"Chatot",
    u"Spiritomb",
    u"Gible",
    u"Gabite",
    u"Garchomp",
    u"Munchlax",
    u"Riolu",
    u"Lucario",
    u"Hippopotas",
    u"Hippowdon",
    u"Skorupi",
    u"Drapion",
    u"Croagunk",
    u"Toxicroak",
    u"Carnivine",
    u"Finneon",
    u"Lumineon",
    u"Mantyke",
    u"Snover",
    u"Abomasnow",
    u"Weavile",
    u"Magnezone",
    u"Lickilicky",
    u"Rhyperior",
    u"Tangrowth",
    u"Electivire",
    u"Magmortar",
    u"Togekiss",
    u"Yanmega",
    u"Leafeon",
    u"Glaceon",
    u"Gliscor",
    u"Mamoswine",
    u"Porygon-Z",
    u"Gallade",
    u"Probopass",
    u"Dusknoir",
    u"Froslass",
    u"Rotom",
    u"Uxie",
    u"Mesprit",
    u"Azelf",
    u"Dialga",
    u"Palkia",
    u"Heatran",
    u"Regigigas",
    u"Giratina",
    u"Cresselia",
    u"Phione",
    u"Manaphy",
    u"Darkrai",
    u"Shaymin",
    u"Arceus",
    u"Victini",
    u"Snivy",
    u"Servine",
    u"Serperior",
    u"Tepig",
    u"Pignite",
    u"Emboar",
    u"Oshawott",
    u"Dewott",
    u"Samurott",
    u"Patrat",
    u"Watchog",
    u"Lillipup",
    u"Herdier",
    u"Stoutland",
    u"Purrloin",
    u"Liepard",
    u"Pansage",
    u"Simisage",
    u"Pansear",
    u"Simisear",
    u"Panpour",
    u"Simipour",
    u"Munna",
    u"Musharna",
    u"Pidove",
    u"Tranquill",
    u"Unfezant",
    u"Blitzle",
    u"Zebstrika",
    u"Roggenrola",
    u"Boldore",
    u"Gigalith",
    u"Woobat",
    u"Swoobat",
    u"Drillbur",
    u"Excadrill",
    u"Audino",
    u"Timburr",
    u"Gurdurr",
    u"Conkeldurr",
    u"Tympole",
    u"Palpitoad",
    u"Seismitoad",
    u"Throh",
    u"Sawk",
    u"Sewaddle",
    u"Swadloon",
    u"Leavanny",
    u"Venipede",
    u"Whirlipede",
    u"Scolipede",
    u"Cottonee",
    u"Whimsicott",
    u"Petilil",
    u"Lilligant",
    u"Basculin",
    u"Sandile",
    u"Krokorok",
    u"Krookodile",
    u"Darumaka",
    u"Darmanitan",
    u"Maractus",
    u"Dwebble",
    u"Crustle",
    u"Scraggy",
    u"Scrafty",
    u"Sigilyph",
    u"Yamask",
    u"Cofagrigus",
    u"Tirtouga",
    u"Carracosta",
    u"Archen",
    u"Archeops",
    u"Trubbish",
    u"Garbodor",
    u"Zorua",
    u"Zoroark",
    u"Minccino",
    u"Cinccino",
    u"Gothita",
    u"Gothorita",
    u"Gothitelle",
    u"Solosis",
    u"Duosion",
    u"Reuniclus",
    u"Ducklett",
    u"Swanna",
    u"Vanillite",
    u"Vanillish",
    u"Vanilluxe",
    u"Deerling",
    u"Sawsbuck",
    u"Emolga",
    u"Karrablast",
    u"Escavalier",
    u"Foongus",
    u"Amoonguss",
    u"Frillish",
    u"Jellicent",
    u"Alomomola",
    u"Joltik",
    u"Galvantula",
    u"Ferroseed",
    u"Ferrothorn",
    u"Klink",
    u"Klang",
    u"Klinklang",
    u"Tynamo",
    u"Eelektrik",
    u"Eelektross",
    u"Elgyem",
    u"Beheeyem",
    u"Litwick",
    u"Lampent",
    u"Chandelure",
    u"Axew",
    u"Fraxure",
    u"Haxorus",
    u"Cubchoo",
    u"Beartic",
    u"Cryogonal",
    u"Shelmet",
    u"Accelgor",
    u"Stunfisk",
    u"Mienfoo",
    u"Mienshao",
    u"Druddigon",
    u"Golett",
    u"Golurk",
    u"Pawniard",
    u"Bisharp",
    u"Bouffalant",
    u"Rufflet",
    u"Braviary",
    u"Vullaby",
    u"Mandibuzz",
    u"Heatmor",
    u"Durant",
    u"Deino",
    u"Zweilous",
    u"Hydreigon",
    u"Larvesta",
    u"Volcarona",
    u"Cobalion",
    u"Terrakion",
    u"Virizion",
    u"Tornadus",
    u"Thundurus",
    u"Reshiram",
    u"Zekrom",
    u"Landorus",
    u"Kyurem",
    u"Keldeo",
    u"Meloetta",
    u"Genesect",
    u"Chespin",
    u"Quilladin",
    u"Chesnaught",
    u"Fennekin",
    u"Braixen",
    u"Delphox",
    u"Froakie",
    u"Frogadier",
    u"Greninja",
    u"Bunnelby",
    u"Diggersby",
    u"Fletchling",
    u"Fletchinder",
    u"Talonflame",
    u"Scatterbug",
    u"Spewpa",
    u"Vivillon",
    u"Litleo",
    u"Pyroar",
    u"Flabébé",
    u"Floette",
    u"Florges",
    u"Skiddo",
    u"Gogoat",
    u"Pancham",
    u"Pangoro",
    u"Furfrou",
    u"Espurr",
    u"Meowstic",
    u"Honedge",
    u"Doublade",
    u"Aegislash",
    u"Spritzee",
    u"Aromatisse",
    u"Swirlix",
    u"Slurpuff",
    u"Inkay",
    u"Malamar",
    u"Binacle",
    u"Barbaracle",
    u"Skrelp",
    u"Dragalge",
    u"Clauncher",
    u"Clawitzer",
    u"Helioptile",
    u"Heliolisk",
    u"Tyrunt",
    u"Tyrantrum",
    u"Amaura",
    u"Aurorus",
    u"Sylveon",
    u"Hawlucha",
    u"Dedenne",
    u"Carbink",
    u"Goomy",
    u"Sliggoo",
    u"Goodra",
    u"Klefki",
    u"Phantump",
    u"Trevenant",
    u"Pumpkaboo",
    u"Gourgeist",
    u"Bergmite",
    u"Avalugg",
    u"Noibat",
    u"Noivern",
    u"Xerneas",
    u"Yveltal",
    u"Zygarde",
    u"Diancie",
    u"Hoopa",
    u"Volcanion"
};
static_assert(SIZE(kDebugSpecies) == 721, "Gen VI National Dex range");

// Test 10.1 demonstrated that the speech bubble must close before lists open.
s32 DebugChoice(script::Context& s, const c16* prompt,
                const c16* const* choices, u32 count) {
  s.Talk(prompt);
  s.Wait(15);
  return s.Choose(choices, count, true);
}

bool DebugConfirm(script::Context& s, const c16* prompt) {
  s.ShowMessage(prompt);
  const bool yes = s.AskYesNo(false);
  s.CloseMessage();
  s.Wait(15);
  return yes;
}

// All values are <=999. Write digits without a game formatter with an
// implicit output capacity. Returns the number of characters written.
u32 WriteDebugNumber(c16* out, u32 value) {
  u32 n = 0;
  if (value >= 100) out[n++] = static_cast<c16>(u'0' + value / 100);
  if (value >= 10) out[n++] = static_cast<c16>(u'0' + (value / 10) % 10);
  out[n++] = static_cast<c16>(u'0' + value % 10);
  out[n] = 0;
  return n;
}

s32 DebugQuantity(script::Context& s) {
  static const c16* const options[] = {
    u"1", u"2", u"5", u"10", u"25", u"50", u"99", u"100", u"Custom (1-999)", u"Cancel"
  };
  static const u16 quantities[] = {1, 2, 5, 10, 25, 50, 99, 100};
  const s32 choice = DebugChoice(s, u"How many would you like?", options, SIZE(options));
  if (choice < 0 || choice >= 9) return -1;
  if (choice < 8) return quantities[choice];
  static const c16* const digits[] = {
    u"0",u"1",u"2",u"3",u"4",u"5",u"6",u"7",u"8",u"9",u"Cancel"
  };
  const s32 h = DebugChoice(s, u"Choose the hundreds digit.", digits, SIZE(digits));
  if (h < 0 || h > 9) return -1;
  const s32 t = DebugChoice(s, u"Choose the tens digit.", digits, SIZE(digits));
  if (t < 0 || t > 9) return -1;
  const s32 o = DebugChoice(s, u"Choose the ones digit.", digits, SIZE(digits));
  if (o < 0 || o > 9) return -1;
  return h * 100 + t * 10 + o;
}

void DebugGiveItem(script::Context& s) {
  const c16* choices[32] = {};
  ItemId ids[31] = {};
  u32 n = 0;
  // The first two entries are the registered Bottle Caps; include newly
  // registered custom items automatically (up to 30 per this prototype).
  for (u32 i = 0; i < battle::ItemExtension::GetCount() && n < 30; i++) {
    const auto& spec = battle::ItemExtension::GetItem(i);
    const u32 id = static_cast<u32>(spec.id);
    if (id < battle::ItemExtension::kFirstId || spec.name == nullptr) continue;
    ids[n] = spec.id;
    choices[n++] = spec.name;
  }
  ids[n] = ItemId::kMasterBall;
  choices[n++] = u"Master Ball";
  choices[n] = u"Cancel";
  const s32 choice = DebugChoice(s, u"Which item should I give you?", choices, n + 1);
  if (choice < 0 || static_cast<u32>(choice) >= n) return;
  const ItemId item = ids[choice];
  const s32 quantity = (static_cast<u32>(item)>=812 && static_cast<u32>(item)<=814) ? 1 : DebugQuantity(s);
  if (quantity <= 0 || quantity > 999) return;
  if (!DebugConfirm(s, u"Add these items to your Bag?")) return;
  const u16 amount = static_cast<u16>(quantity);
  const u32 before = s.CountItem(item);
  if (static_cast<u32>(item)>=812 && static_cast<u32>(item)<=814 && before) { s.Talk(u"You already have this checker.");return; }
  if (before > 999 || amount > 999 - before || !s.CanGiveItem(item, amount)) {
    s.Talk(u"There is not enough room in your Bag.");
    return;
  }
  s.GiveItem(item, amount);
  const u32 after = s.CountItem(item);
  if (after != before + amount) {
    s.Talk(u"Check your Bag. The amount added was not what I expected.");
    return;
  }
  s.PlayJingle(script::kJingleItem);
  s.Talk(u"There you go!");
}

s32 DebugChooseSpecies(script::Context& s) {
  static const c16* const regions[] = {
    u"Kanto",u"Johto",u"Hoenn",u"Sinnoh",u"Unova",u"Kalos",u"Cancel"
  };
  static const u16 first[] = {1,152,252,387,494,650};
  static const u16 last[] = {151,251,386,493,649,721};
  const s32 region = DebugChoice(s, u"Choose a National Dex region.", regions, SIZE(regions));
  if (region < 0 || region >= 6) return -1;
  c16 ranges[8][24] = {};
  const c16* range_choices[9] = {};
  u32 count = 0;
  for (u32 start = first[region]; start <= last[region]; start += 25) {
    const u32 end = start + 24 < last[region] ? start + 24 : last[region];
    u32 pos = WriteDebugNumber(ranges[count], start);
    ranges[count][pos++] = u'-';
    WriteDebugNumber(ranges[count] + pos, end);
    range_choices[count] = ranges[count];
    count++;
  }
  range_choices[count] = u"Cancel";
  const s32 group = DebugChoice(s, u"Choose a National Dex number range.", range_choices, count + 1);
  if (group < 0 || static_cast<u32>(group) >= count) return -1;
  const u32 start = first[region] + static_cast<u32>(group) * 25;
  const u32 end = start + 24 < last[region] ? start + 24 : last[region];
  const c16* choices[26] = {};
  for (u32 i = start; i <= end; i++) choices[i-start] = kDebugSpecies[i-1];
  const u32 size = end - start + 1;
  choices[size] = u"Cancel";
  const s32 choice = DebugChoice(s, u"Which Pokemon should appear?", choices, size + 1);
  if (choice < 0 || static_cast<u32>(choice) >= size) return -1;
  return static_cast<s32>(start) + choice;
}

s32 DebugChooseLevel(script::Context& s) {
  static const c16* const ranges[] = {
    u"1-10",u"11-20",u"21-30",u"31-40",u"41-50",
    u"51-60",u"61-70",u"71-80",u"81-90",u"91-100",u"Cancel"
  };
  const s32 range = DebugChoice(s, u"Choose a level range.", ranges, SIZE(ranges));
  if (range < 0 || range >= 10) return -1;
  c16 labels[10][4] = {};
  const c16* choices[11] = {};
  for (u32 i = 0; i < 10; i++) {
    WriteDebugNumber(labels[i], static_cast<u32>(range) * 10 + i + 1);
    choices[i] = labels[i];
  }
  choices[10] = u"Cancel";
  const s32 choice = DebugChoice(s, u"Choose the exact level.", choices, SIZE(choices));
  if (choice < 0 || choice >= 10) return -1;
  return range * 10 + choice + 1;
}

void ZinniaDebug(script::Context& s) {
  s32 species = -1, level = -1;
  ShinyRoll shiny_roll = ShinyRoll::kNotShiny;
  {
    script::Conversation talk(s);
    static const c16* const actions[] = {u"Spawn Item", u"Pokemon Encounter", u"Cancel"};
    const s32 action = DebugChoice(s, u"What would you like to test today?", actions, SIZE(actions));
    if (action == 0) {
      DebugGiveItem(s);
      return;
    }
    if (action != 1) return;
    species = DebugChooseSpecies(s);
    if (species < 1 || species > 721) return;
    level = DebugChooseLevel(s);
    if (level < 1 || level > 100) return;
    static const c16* const shiny_options[] = {
      u"Normal", u"Shiny", u"Random", u"Cancel"
    };
    const s32 shiny_choice = DebugChoice(s, u"Should this Pokemon be shiny?",
                                          shiny_options, SIZE(shiny_options));
    if (shiny_choice < 0 || shiny_choice >= 3) return;
    if (shiny_choice == 1) shiny_roll = ShinyRoll::kShiny;
    else if (shiny_choice == 2) shiny_roll = ShinyRoll::kRandom;
    if (!DebugConfirm(s, u"Start the wild encounter now?")) return;
  } // End conversation before the battle, including the loss path.
  // Anastasia 1.4 relocates DllField's static table from file 0xF1B20
  // to 0x10E9B8 (internal relocation at 0x1223B4).
  // The actual CallStaticEncounter function loads the table pointer from
  // its relocated literal at 0x77D1F0. Use that pointer, not the old table.
  constexpr uptr kTableLiteral = overworld::address::kCallStaticEncounter + 0x12C;
  constexpr uptr kExpectedTable = pokemon::address::kStaticEncounterTable + 0x1CE98;
  const uptr table = *reinterpret_cast<const volatile uptr*>(kTableLiteral);
  if (table != kExpectedTable) {
    ui::Log::Print(u"Debug encounter: unexpected table %x (expected %x)",
                   static_cast<u32>(table), static_cast<u32>(kExpectedTable));
    s.Talk(u"Debug encounter table mismatch. No battle started.");
    return;
  }
  auto* row = reinterpret_cast<overworld::StaticEncounter*>(table) +
      static_cast<u32>(overworld::StaticEncounterId::kWurmple);
  if (row->species != SpeciesId::kWurmple || row->level != 3 ||
      row->form != FormId::kNormal) {
    ui::Log::Print(u"Debug encounter: borrowed row mismatch");
    s.Talk(u"Debug encounter slot mismatch. No battle started.");
    return;
  }
  s.WildBattle(static_cast<SpeciesId>(species), static_cast<u8>(level),
               FormId::kNormal, row, shiny_roll);
}
} // namespace


#ifdef GAME_ORAS
namespace {
// Shop catalogue: explicit item IDs verified against Gen VI constants.
// Each category fits the 60-entry native shop buffer.
static const pokemon::ShopItem kShopBalls[]={
  {ItemId::kPokeBall,0,200},
  {ItemId::kPremierBall,0,20},
  {ItemId::kGreatBall,0,600},
  {ItemId::kUltraBall,0,1200},
  {ItemId::kHealBall,0,300},
  {ItemId::kLuxuryBall,0,1000},
  {ItemId::kFriendBall,0,1000},
  {ItemId::kNetBall,0,1000},
  {ItemId::kDiveBall,0,1000},
  {ItemId::kNestBall,0,1000},
  {ItemId::kRepeatBall,0,1000},
  {ItemId::kTimerBall,0,1000},
  {ItemId::kDuskBall,0,1200},
  {ItemId::kQuickBall,0,1500},
  {ItemId::kFastBall,0,1000},
  {ItemId::kLevelBall,0,1000},
  {ItemId::kLureBall,0,1000},
  {ItemId::kHeavyBall,0,1000},
  {ItemId::kLoveBall,0,1000},
  {ItemId::kMoonBall,0,1000},
  {ItemId::kSafariBall,0,600},
  {ItemId::kSportBall,0,600},
  {ItemId::kDreamBall,0,1000},
  {ItemId::kCherishBall,0,1000}
};
static const pokemon::ShopItem kShopEvolution[]={
  {ItemId::kFireStone,0,2100},
  {ItemId::kWaterStone,0,2100},
  {ItemId::kThunderStone,0,2100},
  {ItemId::kLeafStone,0,2100},
  {ItemId::kMoonStone,0,2100},
  {ItemId::kSunStone,0,2100},
  {ItemId::kShinyStone,0,2100},
  {ItemId::kDuskStone,0,2100},
  {ItemId::kDawnStone,0,2100},
  {ItemId::kKingsRock,0,3000},
  {ItemId::kMetalCoat,0,3000},
  {ItemId::kDragonScale,0,3000},
  {ItemId::kUpGrade,0,3000},
  {ItemId::kDubiousDisc,0,3000},
  {ItemId::kDeepSeaTooth,0,3000},
  {ItemId::kDeepSeaScale,0,3000},
  {ItemId::kProtector,0,3000},
  {ItemId::kElectirizer,0,3000},
  {ItemId::kMagmarizer,0,3000},
  {ItemId::kReaperCloth,0,3000},
  {ItemId::kPrismScale,0,3000},
  {ItemId::kWhippedDream,0,3000},
  {ItemId::kSachet,0,3000},
  {ItemId::kOvalStone,0,3000},
  {ItemId::kRazorClaw,0,3000},
  {ItemId::kRazorFang,0,3000}
};
static const pokemon::ShopItem kShopFossils[]={
  {ItemId::kHelixFossil,0,5000},
  {ItemId::kDomeFossil,0,5000},
  {ItemId::kOldAmber,0,5000},
  {ItemId::kRootFossil,0,5000},
  {ItemId::kClawFossil,0,5000},
  {ItemId::kSkullFossil,0,5000},
  {ItemId::kArmorFossil,0,5000},
  {ItemId::kCoverFossil,0,5000},
  {ItemId::kPlumeFossil,0,5000},
  {ItemId::kJawFossil,0,5000},
  {ItemId::kSailFossil,0,5000}
};
static const pokemon::ShopItem kShopTraining[]={
  {ItemId::kAbilityCapsule,0,15000},
  {ItemId::kHeartScale,0,1000},
  {ItemId::kHpUp,0,500},
  {ItemId::kProtein,0,500},
  {ItemId::kIron,0,500},
  {ItemId::kCalcium,0,500},
  {ItemId::kZinc,0,500},
  {ItemId::kCarbos,0,500},
  {ItemId::kPpUp,0,3000},
  {ItemId::kPpMax,0,9000},
  {ItemId::kPomegBerry,0,200},
  {ItemId::kKelpsyBerry,0,200},
  {ItemId::kQualotBerry,0,200},
  {ItemId::kHondewBerry,0,200},
  {ItemId::kGrepaBerry,0,200},
  {ItemId::kTamatoBerry,0,200},
  {ItemId::kDestinyKnot,0,5000},
  {ItemId::kEverstone,0,2000},
  {ItemId::kPowerWeight,0,5000},
  {ItemId::kPowerBracer,0,5000},
  {ItemId::kPowerBelt,0,5000},
  {ItemId::kPowerLens,0,5000},
  {ItemId::kPowerBand,0,5000},
  {ItemId::kPowerAnklet,0,5000},
  {ItemId::kMachoBrace,0,3000},
  {ItemId::kSootheBell,0,3000},
  {ItemId::kLuckyEgg,0,10000},
  {ItemId::kSeaIncense,0,3000},
  {ItemId::kLaxIncense,0,3000},
  {ItemId::kRoseIncense,0,3000},
  {ItemId::kPureIncense,0,3000},
  {ItemId::kRockIncense,0,3000},
  {ItemId::kOddIncense,0,3000},
  {ItemId::kLuckIncense,0,3000},
  {ItemId::kFullIncense,0,3000},
  {ItemId::kWaveIncense,0,3000}
};
static const pokemon::ShopItem kShopLegendary[]={
  {ItemId::kFlamePlate,0,3000},
  {ItemId::kSplashPlate,0,3000},
  {ItemId::kZapPlate,0,3000},
  {ItemId::kMeadowPlate,0,3000},
  {ItemId::kIciclePlate,0,3000},
  {ItemId::kFistPlate,0,3000},
  {ItemId::kToxicPlate,0,3000},
  {ItemId::kEarthPlate,0,3000},
  {ItemId::kSkyPlate,0,3000},
  {ItemId::kMindPlate,0,3000},
  {ItemId::kInsectPlate,0,3000},
  {ItemId::kStonePlate,0,3000},
  {ItemId::kSpookyPlate,0,3000},
  {ItemId::kDracoPlate,0,3000},
  {ItemId::kDreadPlate,0,3000},
  {ItemId::kIronPlate,0,3000},
  {ItemId::kPixiePlate,0,3000},
  {ItemId::kBurnDrive,0,3000},
  {ItemId::kChillDrive,0,3000},
  {ItemId::kDougeDrive,0,3000},
  {ItemId::kShockDrive,0,3000},
  {ItemId::kAdamantOrb,0,10000},
  {ItemId::kLustrousOrb,0,10000},
  {ItemId::kGriseousOrb,0,10000}
};
static const pokemon::ShopItem kShopMegaA[]={
  {ItemId::kAbomasite,0,25000},
  {ItemId::kAbsolite,0,25000},
  {ItemId::kAerodactylite,0,25000},
  {ItemId::kAggronite,0,25000},
  {ItemId::kAlakazite,0,25000},
  {ItemId::kAltarianite,0,25000},
  {ItemId::kAmpharosite,0,25000},
  {ItemId::kAudinite,0,25000},
  {ItemId::kBanettite,0,25000},
  {ItemId::kBeedrillite,0,25000},
  {ItemId::kBlastoisinite,0,25000},
  {ItemId::kBlazikenite,0,25000},
  {ItemId::kCameruptite,0,25000},
  {ItemId::kCharizarditeX,0,25000},
  {ItemId::kCharizarditeY,0,25000},
  {ItemId::kDiancite,0,25000},
  {ItemId::kGalladite,0,25000},
  {ItemId::kGarchompite,0,25000},
  {ItemId::kGardevoirite,0,25000},
  {ItemId::kGengarite,0,25000},
  {ItemId::kGlalitite,0,25000},
  {ItemId::kGyaradosite,0,25000},
  {ItemId::kHeracronite,0,25000},
  {ItemId::kHoundoominite,0,25000}
};
static const pokemon::ShopItem kShopMegaB[]={
  {ItemId::kKangaskhanite,0,25000},
  {ItemId::kLatiasite,0,25000},
  {ItemId::kLatiosite,0,25000},
  {ItemId::kLopunnite,0,25000},
  {ItemId::kLucarionite,0,25000},
  {ItemId::kManectite,0,25000},
  {ItemId::kMawilite,0,25000},
  {ItemId::kMedichamite,0,25000},
  {ItemId::kMetagrossite,0,25000},
  {ItemId::kMewtwoniteX,0,25000},
  {ItemId::kMewtwoniteY,0,25000},
  {ItemId::kPidgeotite,0,25000},
  {ItemId::kPinsirite,0,25000},
  {ItemId::kSablenite,0,25000},
  {ItemId::kSalamencite,0,25000},
  {ItemId::kSceptilite,0,25000},
  {ItemId::kScizorite,0,25000},
  {ItemId::kSharpedonite,0,25000},
  {ItemId::kSlowbronite,0,25000},
  {ItemId::kSteelixite,0,25000},
  {ItemId::kSwampertite,0,25000},
  {ItemId::kTyranitarite,0,25000},
  {ItemId::kVenusaurite,0,25000}
};
static const pokemon::ShopItem kShopBP[]={
  {ItemId::kFlameOrb,0,16},
  {ItemId::kToxicOrb,0,16},
  {ItemId::kPowerHerb,0,32},
  {ItemId::kWhiteHerb,0,32},
  {ItemId::kRedCard,0,32},
  {ItemId::kWeaknessPolicy,0,32},
  {ItemId::kChoiceBand,0,48},
  {ItemId::kChoiceSpecs,0,48},
  {ItemId::kChoiceScarf,0,48},
  {ItemId::kLifeOrb,0,48},
  {ItemId::kAssaultVest,0,48},
  {ItemId::kFocusSash,0,48},
  {ItemId::kFocusBand,0,48},
  {ItemId::kExpertBelt,0,48},
  {ItemId::kAirBalloon,0,48},
  {ItemId::kSafetyGoggles,0,48},
  {ItemId::kMuscleBand,0,48},
  {ItemId::kWiseGlasses,0,48},
  {ItemId::kScopeLens,0,48},
  {ItemId::kWideLens,0,48},
  {ItemId::kZoomLens,0,48},
  {ItemId::kBrightPowder,0,48},
  {ItemId::kBindingBand,0,48},
  {ItemId::kIronBall,0,48},
  {ItemId::kLeftovers,0,48},
  {ItemId::kBlackSludge,0,48},
  {ItemId::kEviolite,0,48},
  {ItemId::kRockyHelmet,0,48},
  {ItemId::kLightClay,0,32},
  {ItemId::kMentalHerb,0,32},
  {ItemId::kQuickClaw,0,32},
  {ItemId::kShedShell,0,32},
  {ItemId::kDampRock,0,16},
  {ItemId::kHeatRock,0,16},
  {ItemId::kIcyRock,0,16},
  {ItemId::kSmoothRock,0,16}
};
void ShopUpsert(pokemon::ShopData* data,ItemId id,u32 price){
  if(!data||data->count>pokemon::ShopData::kMaxItems)return;
  for(u32 i=0;i<data->count;++i)if(data->items[i].id==id){data->items[i].price=price;return;}
  if(data->count<pokemon::ShopData::kMaxItems)data->items[data->count++]={id,0,price};
}
template<unsigned N> void ShopGroup(pokemon::ShopData* data,const pokemon::ShopItem (&items)[N]){
  for(const auto& item:items)ShopUpsert(data,item.id,item.price);
}
void ShopCandy(pokemon::ShopData* data,u32 badges,bool champion){
  ShopUpsert(data,kExpXS,100);ShopUpsert(data,kExpS,800);
  if(badges>=3||champion)ShopUpsert(data,kExpM,3000);
  if(badges>=8||champion){ShopUpsert(data,kExpL,10000);ShopUpsert(data,ItemId::kRareCandy,20000);}
  if(champion)ShopUpsert(data,kExpXL,30000);
}
void ShopEnhance(pokemon::ShopData* data,u32 badges,bool champion,bool lily){
  if(badges>=3||champion)ShopUpsert(data,kEvolutionPrism,5000);
  if(lily||badges>=6||champion){
    ShopUpsert(data,kFormCrystal,5000);ShopUpsert(data,kBlankTraining,2500);ShopUpsert(data,kResetMochi,5000);
  }
  if(badges>=8||champion){
    ShopUpsert(data,kSilverBottleCap,10000);ShopUpsert(data,kBlankCap,2500);ShopUpsert(data,kBlackCap,15000);
    ShopUpsert(data,kSilverTraining,5000);ShopUpsert(data,kNatureMint,10000);ShopUpsert(data,kBondCrystal,25000);
  }
  if(champion){ShopUpsert(data,kGoldenBottleCap,60000);ShopUpsert(data,kGoldenTraining,20000);ShopUpsert(data,kAbilityPatch,50000);}
}
template<unsigned N> u32 ShopPrice(ItemId id,const pokemon::ShopItem (&items)[N]){
  for(const auto& item:items)if(item.id==id)return item.price;return 0;
}
}
void AnastasiaPatchShop(pokemon::ShopData* data,ShopType type,u32 id,bool for_sale){
  (void)id;(void)for_sale;
  if(!data||data->count>pokemon::ShopData::kMaxItems||READ32(sys::address::kGameManager)==0)return;
  u32 zone=static_cast<u32>(core::DataManager::GetInstance().GetPlayerZone());
  const bool resort=(zone>=209&&zone<=213)||(zone>=516&&zone<=524);
  if(type==ShopType::kBattlePoint){
    if(resort)ShopGroup(data,kShopBP);
    return;
  }
  if(type!=ShopType::kNormal)return;
  const bool champion=Champion();
  const u32 badges=Badges();
  // All native entries remain; only existing prices and extra stock change.
  // Keep dedicated BP goods out of any newly authored money stock.
  if(zone==229||zone==285){
    ShopGroup(data,kShopBalls);
    ShopCandy(data,badges,champion);
    if(champion)ShopUpsert(data,ItemId::kMasterBall,100000);
    if(zone==285)ShopEnhance(data,badges,champion,false);
  }
  if(zone==260)ShopCandy(data,badges,champion);
  if(zone==279&&(badges>=3||champion)){ShopGroup(data,kShopEvolution);ShopUpsert(data,kEvolutionPrism,5000);}
  if(zone==241&&(badges>=6||champion))ShopGroup(data,kShopFossils);
  if(zone==266&&(badges>=3||champion))ShopGroup(data,kShopTraining);
  if(zone==324){ShopCandy(data,badges,champion);ShopEnhance(data,badges,champion,true);}
  if(zone==325){ShopGroup(data,kShopEvolution);ShopGroup(data,kShopFossils);ShopUpsert(data,kEvolutionPrism,5000);}
  if(zone==326)ShopGroup(data,kShopTraining);
  if((zone==331||zone==327)&&(badges>=7||champion)){
    ShopGroup(data,kShopLegendary);
    if(champion){ShopUpsert(data,ItemId::kRedOrb,25000);ShopUpsert(data,ItemId::kBlueOrb,25000);}
  }
  if(zone==302&&champion)ShopGroup(data,kShopMegaA);
  if(zone==342&&champion)ShopGroup(data,kShopMegaB);
  // Restore agreed prices in any native money shop already selling an item.
  for(u32 i=0;i<data->count;++i){
    ItemId item=data->items[i].id;
    u32 price=ShopPrice(item,kShopBalls);
    if(!price)price=ShopPrice(item,kShopEvolution);
    if(!price)price=ShopPrice(item,kShopFossils);
    if(!price)price=ShopPrice(item,kShopTraining);
    if(!price)price=ShopPrice(item,kShopLegendary);
    if(!price)price=ShopPrice(item,kShopMegaA);
    if(!price)price=ShopPrice(item,kShopMegaB);
    if(item==ItemId::kRareCandy)price=20000;
    if(item==ItemId::kMasterBall)price=100000;
    if(item==ItemId::kRedOrb||item==ItemId::kBlueOrb)price=25000;
    if(price)data->items[i].price=price;
  }
}
void AnastasiaPatchItemPrice(pokemon::ItemData* data){
  if(!data)return;
  ItemId id=data->id;
  u32 price=ShopPrice(id,kShopBalls);
  if(!price)price=ShopPrice(id,kShopEvolution);
  if(!price)price=ShopPrice(id,kShopFossils);
  if(!price)price=ShopPrice(id,kShopTraining);
  if(!price)price=ShopPrice(id,kShopLegendary);
  if(!price)price=ShopPrice(id,kShopMegaA);
  if(!price)price=ShopPrice(id,kShopMegaB);
  if(id==ItemId::kRareCandy)price=20000;
  if(id==ItemId::kMasterBall)price=60000; // u16 native price; shop uses u32.
  if(id==ItemId::kRedOrb||id==ItemId::kBlueOrb)price=25000;
  if(price)data->price=static_cast<u16>(price);
}
#endif

void SetUpHack() {
  RegisterGoldenBottleCap();
  RegisterSilverBottleCap();
#ifdef GAME_ORAS
  RegisterTrainingItems();
  script::NativeScript::Register(kSilverFieldScript, SilverFieldMenu);
  script::NativeScript::Register(kStarterItemsScript, GiveStarterCheckers);
#endif
  script::NativeScript::Register(kZinniaDebugScript, ZinniaDebug);
  // The files are read again when they change on the SD card. The player can
  // turn it off on the page Sango Maker.
  core::DataFiles::GetInstance().is_live = true;
  core::DataFiles::Load();
}
