#pragma once

// Minimal QPI subset that matches the on-disk byte layout of qubic-core's
// QPI primitives (id, BitArray, Array, HashMap, HashSet) so a contract
// state file can be parsed and rewritten outside of a node.
//
// The byte layout MUST stay identical to qubic-core/src/contracts/qpi.h
// and qubic-core/src/platform/m256.h. Add new members only at the END
// of structs and only after verifying with qubic-core sources.

#include <cstddef>
#include <cstdint>
#include <cstring>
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

  // Mirrors qpi.h `struct bit { char charValue; }`.
  struct bit
  {
    char charValue;

    bit(bool v = false) : charValue(v ? 1 : 0) {}
    operator bool() const { return charValue != 0; }
  };
  static_assert(sizeof(bit) == 1, "QPI::bit must be 1 byte");

  // Mirrors m256i (qubic-core/src/platform/m256.h). m256i is a 32-byte
  // union with `struct { uint64_t _0,_1,_2,_3; } u64;`. The byte layout of
  // four contiguous uint64s is identical.
  struct id
  {
    uint64 _0{};
    uint64 _1{};
    uint64 _2{};
    uint64 _3{};

    friend bool operator==(const id& a, const id& b)
    {
      return a._0 == b._0 && a._1 == b._1 && a._2 == b._2 && a._3 == b._3;
    }
    friend bool operator!=(const id& a, const id& b) { return !(a == b); }
  };
  static_assert(sizeof(id) == 32, "QPI::id must be 32 bytes");
  static_assert(alignof(id) == 8, "QPI::id alignment must be 8 bytes");

  inline bool isZeroId(const id& v)
  {
    return v._0 == 0 && v._1 == 0 && v._2 == 0 && v._3 == 0;
  }

  struct Asset
  {
    id issuer{};
    uint64 assetName{};
  };
  static_assert(sizeof(Asset) == 40, "QPI::Asset must be 40 bytes");

  template <uint64 L>
  struct BitArray
  {
  private:
    static_assert(L && !(L & (L - 1)), "BitArray capacity must be 2^N");
    static constexpr uint64 _elements = ((L + 63) / 64);
    uint64 _values[_elements]{};

  public:
    static constexpr uint64 capacity() { return L; }

    bit get(uint64 index) const
    {
      return (_values[(index >> 6) & (_elements - 1)] >> (index & 63)) & 1ULL;
    }

    void set(uint64 index, bit value)
    {
      const uint64 word = (index >> 6) & (_elements - 1);
      const uint64 mask = 1ULL << (index & 63);
      const uint64 bitv = static_cast<uint64>(static_cast<bool>(value)) << (index & 63);
      _values[word] = (_values[word] & ~mask) | bitv;
    }

    void setAll(bit value)
    {
      const uint64 v = value ? 0xffffffffffffffffULL : 0ULL;
      for (uint64 i = 0; i < _elements; ++i) _values[i] = v;
    }
  };

  template <typename T, uint64 L>
  struct Array
  {
  private:
    static_assert(L && !(L & (L - 1)), "Array capacity must be 2^N");
    T _values[L]{};

  public:
    static constexpr uint64 capacity() { return L; }

    const T& get(uint64 index) const { return _values[index & (L - 1)]; }
    void set(uint64 index, const T& value) { _values[index & (L - 1)] = value; }

    const T* data() const { return _values; }
    T* data() { return _values; }
  };

  // Default hash falls back to FNV-1a on the raw bytes. This is NOT the same
  // as qubic-core's K12 default, so callers MUST NOT rely on it for any key
  // type that needs to be lookup-compatible with a qubic node. We only keep
  // it so the templates compile for keys we never insert (e.g. uint32, used
  // only for read-side iteration of legacy hash maps).
  template <typename KeyT>
  struct HashFunction
  {
    static uint64 hash(const KeyT& key)
    {
      const auto* p = reinterpret_cast<const std::uint8_t*>(&key);
      uint64 h = 1469598103934665603ULL;
      for (std::size_t i = 0; i < sizeof(KeyT); ++i)
      {
        h ^= p[i];
        h *= 1099511628211ULL;
      }
      return h;
    }
  };

  // Specialization that matches qubic-core: HashFunction<m256i>::hash(key)
  // returns key.u64._0. On-disk the first uint64 is _0, so we use that.
  template <>
  struct HashFunction<id>
  {
    static uint64 hash(const id& key) { return key._0; }
  };

  // The on-disk layout of HashMap<KeyT, ValueT, L> in qubic-core is:
  //   Element { KeyT key; ValueT value; } _elements[L];
  //   uint64 _occupationFlags[(L * 2 + 63) / 64];
  //   uint64 _population;
  //   uint64 _markRemovalCounter;
  //
  // 2 bits per slot inside _occupationFlags:
  //   0b00 = empty, 0b01 = occupied, 0b10 = marked for removal.
  //
  // Lookups probe linearly from `hash(key) & (L-1)` and stop on state==0.
  // This implementation reproduces the same probing behavior so anything
  // we write here is found by a real qubic node at runtime.
  template <typename KeyT, typename ValueT, uint64 L, typename HashFunc = HashFunction<KeyT>>
  struct HashMap
  {
    static_assert(L && !(L & (L - 1)), "HashMap capacity must be 2^N");

    struct KeyValuePair
    {
      KeyT key{};
      ValueT value{};
    };

    KeyValuePair _elements[L]{};
    uint64 _occupationFlags[(L * 2 + 63) / 64]{};
    uint64 _population{};
    uint64 _markRemovalCounter{};

  private:
    static constexpr uint64 stateMask = 3ULL;

    uint64 slotState(uint64 index) const
    {
      return (_occupationFlags[index >> 5] >> ((index & 31ULL) << 1ULL)) & stateMask;
    }

    void setSlotState(uint64 index, uint64 state)
    {
      const uint64 shift = ((index & 31ULL) << 1ULL);
      uint64& word = _occupationFlags[index >> 5];
      word = (word & ~(stateMask << shift)) | ((state & stateMask) << shift);
    }

  public:
    static constexpr uint64 capacity() { return L; }
    uint64 population() const { return _population; }

    bool contains(const KeyT& key) const { return getElementIndex(key) != -1; }

    bool get(const KeyT& key, ValueT& value) const
    {
      const sint64 idx = getElementIndex(key);
      if (idx < 0) return false;
      value = _elements[static_cast<std::size_t>(idx)].value;
      return true;
    }

    bool replace(const KeyT& key, const ValueT& value)
    {
      const sint64 idx = getElementIndex(key);
      if (idx < 0) return false;
      _elements[static_cast<std::size_t>(idx)].value = value;
      return true;
    }

    // Insert or replace. Returns the slot index, or -1 if the map is full
    // and the key isn't already present.
    sint64 set(const KeyT& key, const ValueT& value)
    {
      sint64 firstTombstone = -1;
      uint64 index = HashFunc::hash(key) & (L - 1);

      for (uint64 probe = 0; probe < L; ++probe)
      {
        const uint64 state = slotState(index);
        if (state == 0)
        {
          const uint64 target = (firstTombstone >= 0) ? static_cast<uint64>(firstTombstone) : index;
          setSlotState(target, 1);
          _elements[target].key = key;
          _elements[target].value = value;
          ++_population;
          return static_cast<sint64>(target);
        }
        if (state == 1)
        {
          if (_elements[index].key == key)
          {
            _elements[index].value = value;
            return static_cast<sint64>(index);
          }
        }
        else if (state == 2)
        {
          if (firstTombstone < 0) firstTombstone = static_cast<sint64>(index);
        }
        index = (index + 1) & (L - 1);
      }

      if (firstTombstone >= 0)
      {
        const uint64 target = static_cast<uint64>(firstTombstone);
        setSlotState(target, 1);
        _elements[target].key = key;
        _elements[target].value = value;
        ++_population;
        return firstTombstone;
      }

      return -1;
    }

    sint64 getElementIndex(const KeyT& key) const
    {
      uint64 index = HashFunc::hash(key) & (L - 1);
      for (uint64 probe = 0; probe < L; ++probe)
      {
        const uint64 state = slotState(index);
        if (state == 0) return -1;
        if (state == 1 && _elements[index].key == key) return static_cast<sint64>(index);
        index = (index + 1) & (L - 1);
      }
      return -1;
    }

    bool occupiedAt(uint64 index) const { return slotState(index) == 1; }
    const KeyT& keyAt(uint64 index) const { return _elements[index & (L - 1)].key; }
    const ValueT& valueAt(uint64 index) const { return _elements[index & (L - 1)].value; }
  };

  // HashSet has the same on-disk layout as HashMap minus the value field
  // (qubic-core/src/contracts/qpi.h):
  //   KeyT _keys[L];
  //   uint64 _occupationFlags[(L * 2 + 63) / 64];
  //   uint64 _population;
  //   uint64 _markRemovalCounter;
  template <typename KeyT, uint64 L, typename HashFunc = HashFunction<KeyT>>
  struct HashSet
  {
    static_assert(L && !(L & (L - 1)), "HashSet capacity must be 2^N");

    KeyT _keys[L]{};
    uint64 _occupationFlags[(L * 2 + 63) / 64]{};
    uint64 _population{};
    uint64 _markRemovalCounter{};

  private:
    static constexpr uint64 stateMask = 3ULL;

    uint64 slotState(uint64 index) const
    {
      return (_occupationFlags[index >> 5] >> ((index & 31ULL) << 1ULL)) & stateMask;
    }

    void setSlotState(uint64 index, uint64 state)
    {
      const uint64 shift = ((index & 31ULL) << 1ULL);
      uint64& word = _occupationFlags[index >> 5];
      word = (word & ~(stateMask << shift)) | ((state & stateMask) << shift);
    }

  public:
    static constexpr uint64 capacity() { return L; }
    uint64 population() const { return _population; }

    sint64 getElementIndex(const KeyT& key) const
    {
      uint64 index = HashFunc::hash(key) & (L - 1);
      for (uint64 probe = 0; probe < L; ++probe)
      {
        const uint64 state = slotState(index);
        if (state == 0) return -1;
        if (state == 1 && _keys[index] == key) return static_cast<sint64>(index);
        index = (index + 1) & (L - 1);
      }
      return -1;
    }

    bool contains(const KeyT& key) const { return getElementIndex(key) != -1; }

    // Insert key. No-op when key already present. Returns slot index, or -1
    // if the set is full and the key wasn't found.
    sint64 add(const KeyT& key)
    {
      sint64 firstTombstone = -1;
      uint64 index = HashFunc::hash(key) & (L - 1);

      for (uint64 probe = 0; probe < L; ++probe)
      {
        const uint64 state = slotState(index);
        if (state == 0)
        {
          const uint64 target = (firstTombstone >= 0) ? static_cast<uint64>(firstTombstone) : index;
          setSlotState(target, 1);
          _keys[target] = key;
          ++_population;
          return static_cast<sint64>(target);
        }
        if (state == 1)
        {
          if (_keys[index] == key) return static_cast<sint64>(index);
        }
        else if (state == 2)
        {
          if (firstTombstone < 0) firstTombstone = static_cast<sint64>(index);
        }
        index = (index + 1) & (L - 1);
      }

      if (firstTombstone >= 0)
      {
        const uint64 target = static_cast<uint64>(firstTombstone);
        setSlotState(target, 1);
        _keys[target] = key;
        ++_population;
        return firstTombstone;
      }

      return -1;
    }

    bool occupiedAt(uint64 index) const { return slotState(index) == 1; }
    const KeyT& keyAt(uint64 index) const { return _keys[index & (L - 1)]; }
  };
}
