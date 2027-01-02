#pragma once
#include <cstdint>

extern "C" {
int wasm_prepare_input(const char* text);
const char* wasm_get_last_error();
uint64_t wasm_bruteforce_range(int index, uint64_t start, uint64_t end);
uint64_t wasm_get_turn_processed();
int wasm_get_found_seeds();
int wasm_get_found_turn();
int wasm_get_input_turns(int index);
const char* wasm_search_dump(int index, uint64_t seed, int threads, int dropbug);
}
