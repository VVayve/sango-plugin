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
