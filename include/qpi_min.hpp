#pragma once

// Minimal subset of QPI layout types required to compute the binary layout of QRaffle contract state.
// This file intentionally contains ONLY POD-like data layout (no contract runtime hooks).
//
// IMPORTANT:
// - Layout must match Qubic Core's qpi.h (id, Asset, Array, HashMap, HashSet) for state-file migration.
// - Do not change packing pragmas. We rely on the platform's natural alignment, as Qubic does.

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace QPI
{
  using uint8  = std::uint8_t;
  using uint16 = std::uint16_t;
  using uint32 = std::uint32_t;
  using uint64 = std::uint64_t;

  using sint8  = std::int8_t;
  using sint16 = std::int16_t;
  using sint32 = std::int32_t;
  using sint64 = std::int64_t;

  using bit = bool;

  // Qubic's id is a 256-bit value (m256i) with 32 bytes and 8-byte alignment.
  struct id
  {
    uint64 _0;
    uint64 _1;
    uint64 _2;
    uint64 _3;
  };
  static_assert(sizeof(id) == 32, "id must be 32 bytes");
  static_assert(alignof(id) == 8, "id alignment must be 8 bytes");

  struct Asset
  {
    id issuer;
    uint64 assetName;
  };

  template <typename T, uint64 L>
  struct Array
  {
    T _values[L];
  };

  // HashFunction is declared for compatibility with QPI's template signature.
  // It is never invoked by this migration tool.
  template <typename KeyT>
  class HashFunction
  {
  public:
    static uint64 hash(const KeyT&);
  };

  // HashMap layout matches QPI:
  // - element storage: KeyValuePair[L]
  // - 2-bit occupancy flags per element
  // - population counters
  template <typename KeyT, typename ValueT, uint64 L, typename HashFunc = HashFunction<KeyT>>
  struct HashMap
  {
    static_assert(L && !(L & (L - 1)), "HashMap capacity must be 2^N");

    struct KeyValuePair
    {
      KeyT key;
      ValueT value;
    };

    KeyValuePair _elements[L];

    // 2 bits per element: 0b00 free, 0b01 used, 0b10 marked-for-removal, 0b11 unused.
    uint64 _occupationFlags[(L * 2 + 63) / 64];

    uint64 _population;
    uint64 _markRemovalCounter;
  };

  // HashSet layout matches QPI:
  // - key storage: KeyT[L]
  // - 2-bit occupancy flags per element
  // - population counters
  template <typename KeyT, uint64 L, typename HashFunc = HashFunction<KeyT>>
  struct HashSet
  {
    static_assert(L && !(L & (L - 1)), "HashSet capacity must be 2^N");

    KeyT _keys[L];

    uint64 _occupationFlags[(L * 2 + 63) / 64];

    uint64 _population;
    uint64 _markRemovalCounter;
  };
}
