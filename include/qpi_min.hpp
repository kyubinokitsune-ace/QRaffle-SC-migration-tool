#pragma once
#include <cstdint>
#include <type_traits>

// Minimal subset of QPI data-structure layouts needed for *binary-compatible*
// contract state migration.
//
// IMPORTANT:
// - This header is NOT a full QPI implementation.
// - It only mirrors the *memory layout* of types used by QRaffle state,
//   so we can read/transform the persisted state blob safely.

namespace qpi_min {

  using uint8  = std::uint8_t;
  using uint16 = std::uint16_t;
  using uint32 = std::uint32_t;
  using uint64 = std::uint64_t;

  using sint8  = std::int8_t;
  using sint16 = std::int16_t;
  using sint32 = std::int32_t;
  using sint64 = std::int64_t;

  using bit = bool;

  // In Qubic Core, `id` is `typedef m256i id;` where `m256i` is a union of 32 bytes
  // with *natural alignment* (max member alignment = 8 via uint64_t).
  union id
  {
      uint8  u8[32];
      uint16 u16[16];
      uint32 u32[8];
      uint64 u64[4];
  };
  static_assert(sizeof(id) == 32, "id must be 32 bytes");
  static_assert(alignof(id) == alignof(uint64), "id alignment must be 8 bytes on typical platforms");

  struct Asset
  {
      id     issuer;
      uint64 assetName;
  };
  static_assert(sizeof(Asset) == 40, "Asset layout mismatch (expected 32 + 8)");

  // QPI Array is a thin wrapper around a fixed-size array.
  template <typename T, uint64 L>
  struct Array
  {
      T _values[L];

      // Helpers (not used by the migrator logic but handy for debugging/tests).
      constexpr uint64 capacity() const { return L; }
      T&       get(uint64 i)       { return _values[i]; }
      const T& get(uint64 i) const { return _values[i]; }
      void     set(uint64 i, const T& v) { _values[i] = v; }
  };

  // QPI HashMap / HashSet layout (data members only).
  // In QPI, both have an optional HashFunc template parameter that does not affect layout.
  template <typename KeyT, typename ValueT, uint64 L, typename HashFunc = void>
  struct HashMap
  {
      static_assert(L && !(L & (L - 1)), "HashMap capacity must be power of two");
      struct Element { KeyT key; ValueT value; };

      Element _elements[L];
      uint64  _occupationFlags[(L * 2 + 63) / 64];
      uint64  _population;
      uint64  _markRemovalCounter;
  };

  template <typename KeyT, uint64 L, typename HashFunc = void>
  struct HashSet
  {
      static_assert(L && !(L & (L - 1)), "HashSet capacity must be power of two");
      KeyT   _keys[L];
      uint64 _occupationFlags[(L * 2 + 63) / 64];
      uint64 _population;
      uint64 _markRemovalCounter;
  };

}