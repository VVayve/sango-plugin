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
#include "battle/patch/item_extension.h"
#include "pokemon/native/core_data.h"
#include "savedata/native/pokemon_team.h"

namespace {
constexpr ItemId kGoldenBottleCap = static_cast<ItemId>(810);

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
      ItemId::kHeartScale, nullptr, nullptr, 0,
      CanUseGoldenBottleCap, UseGoldenBottleCap, nullptr, false});
}

constexpr ItemId kSilverBottleCap = static_cast<ItemId>(811);
// Test 9: select a stat in the existing frame-driven Sango menu first.
// Zero is deliberately disarmed; a successful use clears the selection.
u8 silver_stat = 0;
const c8* kSilverStats[] = {
    "None", "HP", "Attack", "Defense", "Sp. Attack", "Sp. Defense", "Speed"
};

bool CanUseSilverBottleCap(const pokemon::CoreData& p) {
  if (p.species == SpeciesId::kNone || p.is_egg) return false;
  switch (silver_stat) {
    case 1: return p.iv_hp < 31;
    case 2: return p.iv_attack < 31;
    case 3: return p.iv_defense < 31;
    case 4: return p.iv_special_attack < 31;
    case 5: return p.iv_special_defense < 31;
    case 6: return p.iv_speed < 31;
    default: return false;
  }
}

const c16* UseSilverBottleCap(pokemon::CoreData& p) {
  // RecoverHook rechecks eligibility before calling this function.
  const u8 selected = silver_stat;
  silver_stat = 0;
  switch (selected) {
    case 1: p.iv_hp = 31; return u"{pokemon}'s HP IV is now 31!";
    case 2: p.iv_attack = 31; return u"{pokemon}'s Attack IV is now 31!";
    case 3: p.iv_defense = 31; return u"{pokemon}'s Defense IV is now 31!";
    case 4: p.iv_special_attack = 31; return u"{pokemon}'s Sp. Atk IV is now 31!";
    case 5: p.iv_special_defense = 31; return u"{pokemon}'s Sp. Def IV is now 31!";
    case 6: p.iv_speed = 31; return u"{pokemon}'s Speed IV is now 31!";
    default: return nullptr;
  }
}

void RegisterSilverBottleCap() {
  battle::ItemExtension::AddItem({
      kSilverBottleCap, u"Silver Bottle Cap",
      u"Maximizes one IV. Select a stat in\nSango before using it on a Pokemon.",
      ItemId::kHeartScale, nullptr, nullptr, 0,
      CanUseSilverBottleCap, UseSilverBottleCap, nullptr, false});
}
} // namespace

void LoadHackMenu(ui::MainApplication& app, void* args) {
  app.AddSection("Anastasia - Test 9")
     .Add("Silver Bottle Cap stat", silver_stat)
     .WithArray(kSilverStats, SIZE(kSilverStats))
     .WithDescription("Choose one IV before Bag use. None disarms the cap. "
                      "A successful use resets the selection to None.");
  ui::LoadTopPage(app, args);
}

void SetUpHack() {
  RegisterGoldenBottleCap();
  RegisterSilverBottleCap();
  // The files are read again when they change on the SD card. The player can
  // turn it off on the page Sango Maker.
  core::DataFiles::GetInstance().is_live = true;
  core::DataFiles::Load();
}

namespace {
u32 ReadSilverIV(const pokemon::CoreData& p, u32 stat) {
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
bool SameSilverTarget(const pokemon::CoreData& a, const pokemon::CoreData& b) {
  return a.encryption_key == b.encryption_key && a.id == b.id &&
      a.shiny_id == b.shiny_id && a.species == b.species &&
      a.iv_flags == b.iv_flags;
}
}

// Runs only at the end of the existing Littleroot researcher's story.
// Native overworld list/party UI; never opens a renderer inside the Bag.
void OnAnastasiaResearcherEnd(script::Context& s) {
  if (!s.HasItem(kSilverBottleCap)) return;
  s.ShowMessage(u"Would you like to use a Silver Bottle Cap?");
  const bool wants_cap = s.AskYesNo(true);
  s.CloseMessage();
  if (!wants_cap) return;

  s.Talk(u"Choose the Pokemon you want to train.");
  const s32 slot = s.SelectPokemon();
  if (slot < 0 || slot >= 6) return;
  auto* target = savedata::PokemonTeam::GetInstance().Get(static_cast<u32>(slot));
  if (target == nullptr || target->core == nullptr) return;
  const pokemon::CoreData before = pokemon::ReadPokemon(*target->core);
  if (before.is_egg || before.species == SpeciesId::kNone) {
    s.Talk(u"I cannot train an Egg.");
    return;
  }

  static const c16* const names[] = {
    u"HP", u"Attack", u"Defense", u"Sp. Atk", u"Sp. Def", u"Speed"
  };
  c16 labels[6][24] = {};
  const c16* choices[7] = {};
  bool any_imperfect = false;
  for (u32 i = 0; i < 6; i++) {
    const u32 iv = ReadSilverIV(before, i);
    any_imperfect = any_imperfect || iv < 31;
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
    labels[i][n] = 0;
    choices[i] = labels[i];
  }
  choices[6] = u"Cancel";
  if (!any_imperfect) {
    s.Talk(u"This Pokemon already has perfect IVs!");
    return;
  }

  // The native talk bubble overlaps the upper-right list menu. Dismiss it
  // first and allow the close animation to finish before opening the list.
  s.Talk(u"Which IV should I maximize?");
  s.Wait(15);
  const s32 choice = s.Choose(choices, 7, true);
  if (choice < 0 || choice >= 6) return;
  const u32 stat = static_cast<u32>(choice);
  if (ReadSilverIV(before, stat) == 31) {
    s.Talk(u"That IV is already perfect. Keep your cap!");
    return;
  }
  s.ShowMessage(u"Use one Silver Bottle Cap on this stat?");
  const bool confirmed = s.AskYesNo(true);
  s.CloseMessage();
  if (!confirmed) return;

  // Reacquire the party slot after the UI has yielded. No live decrypted
  // Pokemon data or saved pointer is retained across the confirmation.
  target = savedata::PokemonTeam::GetInstance().Get(static_cast<u32>(slot));
  if (target == nullptr || target->core == nullptr) return;
  const pokemon::CoreData now = pokemon::ReadPokemon(*target->core);
  if (!SameSilverTarget(before, now) || ReadSilverIV(now, stat) >= 31) {
    s.Talk(u"The Pokemon has changed. Please try again.");
    return;
  }

  const u32 count = s.CountItem(kSilverBottleCap);
  if (count == 0) {
    s.Talk(u"You have no Silver Bottle Caps left.");
    return;
  }
  // Check the inventory delta, rather than assuming ItemSub's return value
  // for a custom item. No yield between removing the cap and changing the IV.
  s.TakeItem(kSilverBottleCap, 1);
  const u32 remaining = s.CountItem(kSilverBottleCap);
  if (remaining != count - 1) {
    if (remaining < count) s.GiveItem(kSilverBottleCap, count - remaining);
    s.Talk(u"I could not use the cap. Check your Bag.");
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
  silver_stat = 0;
  s.Talk(u"All done! That IV is now 31.");
}
