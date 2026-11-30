/** @file entrypoint.cc Route 101 grass encounters for Anastasia. */
#include "sango.h"
#include "core/utils.h"
#include "overworld/native/encounter_data.h"
#include "overworld/patch/wild_encounter.h"

namespace {
constexpr SpeciesId kRoute101Species[] = {
    SpeciesId::kCaterpie, SpeciesId::kWeedle, SpeciesId::kPidgey,
    SpeciesId::kRattata, SpeciesId::kSpearow, SpeciesId::kEkans,
    SpeciesId::kNidoranF, SpeciesId::kNidoranM, SpeciesId::kParas,
    SpeciesId::kVenonat, SpeciesId::kMeowth, SpeciesId::kBellsprout,
    SpeciesId::kSentret, SpeciesId::kHoothoot, SpeciesId::kLedyba,
    SpeciesId::kSpinarak, SpeciesId::kHoppip, SpeciesId::kSunkern,
    SpeciesId::kMurkrow, SpeciesId::kPoochyena, SpeciesId::kZigzagoon,
    SpeciesId::kWurmple, SpeciesId::kSurskit, SpeciesId::kSlakoth,
    SpeciesId::kWhismur, SpeciesId::kSkitty, SpeciesId::kStarly,
    SpeciesId::kBidoof, SpeciesId::kKricketot, SpeciesId::kShinx,
    SpeciesId::kBudew, SpeciesId::kBuneary, SpeciesId::kGlameow,
    SpeciesId::kStunky, SpeciesId::kPatrat, SpeciesId::kLillipup,
    SpeciesId::kPurrloin, SpeciesId::kPidove, SpeciesId::kSewaddle,
    SpeciesId::kVenipede, SpeciesId::kBunnelby, SpeciesId::kFletchling,
    SpeciesId::kScatterbug,
};
static_assert(SIZE(kRoute101Species) == 43, "Route 101 needs 43 species");

overworld::PokeInfoOnAction saved_slots[12];
overworld::EncounterData* changed_data = nullptr;
u32 selection_depth = 0;

// 4294967280 is divisible by 43. Rejection removes bounded-RNG modulo bias.
u32 DrawSpeciesIndex() {
  u32 value;
  do {
    value = core::Utils::GetRandomValue(0xffffffffu);
  } while (value >= 4294967280u);
  return value % SIZE(kRoute101Species);
}

void BeforeWildSelection(MapId map_id, overworld::EncounterData* data) {
  if (map_id != MapId::kRoute101 || data == nullptr) return;
  ++selection_depth;
  if (selection_depth != 1) return;
  if (data->GetRate(EncounterMethod::kWalk) == 0 ||
      data->on_walk[0].species == SpeciesId::kNone) return;

  const SpeciesId chosen = kRoute101Species[DrawSpeciesIndex()];
  for (u32 i = 0; i < SIZE(data->on_walk); ++i) {
    saved_slots[i] = data->on_walk[i];
    data->on_walk[i].species = chosen;
    data->on_walk[i].form = FormId::kNormal;
    data->on_walk[i].min_level = 2;
    data->on_walk[i].max_level = 2;
  }
  changed_data = data;
}

void AfterWildSelection(MapId map_id, overworld::EncounterData* data) {
  if (map_id != MapId::kRoute101 || selection_depth == 0) return;
  if (--selection_depth != 0 || changed_data == nullptr) return;
  if (data == changed_data) {
    for (u32 i = 0; i < SIZE(data->on_walk); ++i)
      data->on_walk[i] = saved_slots[i];
  }
  changed_data = nullptr;
}
} // namespace

void SetUpHack() {
  pokemon::Shiny::GetInstance().rate = pokemon::ShinyRate::k1_8;
  auto& encounters = overworld::WildEncounter::GetInstance();
  encounters.on_before_wild_selection = BeforeWildSelection;
  encounters.on_after_wild_selection = AfterWildSelection;
}
