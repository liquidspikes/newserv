#include <phosg/UnitTest.hh>

#include "Map.hh"
#include "QuestScript.hh"
#include "RareItemSet.hh"

void run_static_tests() {
  phosg::log_info_f("-- Quest opcode definitions");
  check_default_quest_opcode_definitions();

  phosg::log_info_f("-- RareItemSet rate calculations");
  for (size_t z = 0; z < 0x100; z++) {
    uint32_t expanded = RareItemSet::expand_rate(z);
    uint8_t reencoded = RareItemSet::compress_rate(expanded);
    if (z == 0) {
      expect_eq(reencoded, 0);
    } else if ((reencoded < 0x28) && (z < 0x28)) {
      if ((z & 7) == 0) {
        expect_eq(1, reencoded & 7);
      } else {
        expect_eq(z & 7, reencoded & 7);
      }
    } else if (z == 0x28) {
      expect_eq(7, reencoded);
    } else if ((z & 7) == 0) {
      expect_eq(z - 1, reencoded);
    } else {
      expect_eq(z, reencoded);
    }
  }

  phosg::log_info_f("-- Dynamic BB party-size rare enemy scaling");
  expect_eq(0u, MapState::scale_rare_rate(0u, 3.0));
  expect_eq(0u, MapState::scale_rare_rate(1000u, 0.0));
  expect_eq(1000u, MapState::scale_rare_rate(1000u, 1.0));
  expect_eq(2000u, MapState::scale_rare_rate(1000u, 2.0));
  expect_eq(3000u, MapState::scale_rare_rate(1000u, 3.0));
  expect_eq(0xFFFFFFFFu, MapState::scale_rare_rate(0x80000000u, 3.0));

  uint32_t r0 = MapState::deterministic_bb_rare_roll(0x12345678u, 10);
  expect_eq(r0, MapState::deterministic_bb_rare_roll(0x12345678u, 10));
  expect_ne(r0, MapState::deterministic_bb_rare_roll(0x12345678u, 11));
  expect_ne(r0, MapState::deterministic_bb_rare_roll(0x87654321u, 10));

  // Verify visited floor lock, monotonic 1p -> 4p promotion, exact 4p -> 1p rollback,
  // Mericarand exclusion, and 16-rare cap.
  std::vector<MapState::BBRareCandidate> cands = {
      {.enemy_index = 10, .floor = 1, .base_rate = 1000, .roll = 500, .is_mericarand = false, .is_default_rare = false, .has_roll = true, .currently_rare = false},
      {.enemy_index = 11, .floor = 1, .base_rate = 1000, .roll = 2500, .is_mericarand = false, .is_default_rare = false, .has_roll = true, .currently_rare = false},
      {.enemy_index = 20, .floor = 2, .base_rate = 1000, .roll = 500, .is_mericarand = false, .is_default_rare = false, .has_roll = true, .currently_rare = false},
      {.enemy_index = 21, .floor = 2, .base_rate = 1000, .roll = 2500, .is_mericarand = false, .is_default_rare = false, .has_roll = true, .currently_rare = false},
      {.enemy_index = 22, .floor = 2, .base_rate = 1000, .roll = 2500, .is_mericarand = true, .is_default_rare = false, .has_roll = true, .currently_rare = false},
  };
  for (uint16_t idx = 30; idx < 50; idx++) {
    cands.push_back(MapState::BBRareCandidate{
        .enemy_index = idx,
        .floor = 3,
        .base_rate = 1000,
        .roll = 2500,
        .is_mericarand = false,
        .is_default_rare = false,
        .has_roll = true,
        .currently_rare = false,
    });
  }

  // Initial 1p roll (no floors visited)
  auto list_1p = MapState::recompute_bb_rare_enemy_candidates(cands, 0u, 1.0);
  expect_eq(2u, list_1p.size());
  expect_eq(10u, list_1p[0]);
  expect_eq(20u, list_1p[1]);

  // Lock floor 1, then scale 1p -> 4p (3.0x): floor 1 frozen (11 stays non-rare),
  // floor 2 promotes 21 (not Mericarand 22), floor 3 fills cap to 16.
  uint32_t visited_f1 = (1u << 1);
  auto list_4p = MapState::recompute_bb_rare_enemy_candidates(cands, visited_f1, 3.0);
  expect_eq(16u, list_4p.size());
  expect_eq(false, cands[1].currently_rare);
  expect_eq(true, cands[3].currently_rare);
  expect_eq(false, cands[4].currently_rare);

  // Drop back 4p -> 1p (1.0x): unvisited floors roll back to exact 1p set; floor 1 stays frozen.
  auto list_back_1p = MapState::recompute_bb_rare_enemy_candidates(cands, visited_f1, 1.0);
  expect_eq(2u, list_back_1p.size());
  expect_eq(10u, list_back_1p[0]);
  expect_eq(20u, list_back_1p[1]);
  expect_eq(false, cands[3].currently_rare);
  expect_eq(true, cands[0].currently_rare);

  phosg::log_info_f("-- All static tests passed");
}
