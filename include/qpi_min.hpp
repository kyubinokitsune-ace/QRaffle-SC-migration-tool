#pragma once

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

  struct bit
  {
    char charValue;

    bit(bool v = false) : charValue(v ? 1 : 0) {}
    operator bool() const { return !!charValue; }
  };
  static_assert(sizeof(bit) == 1, "QPI::bit must be 1 byte");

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
    friend bool operator!=(const id& a, const id& b)
    {
      return !(a == b);
    }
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

  template <uint64 L>
  struct BitArray
  {
  private:
    static_assert(L && !(L & (L - 1)), "The capacity of the BitArray must be 2^N.");
    static constexpr uint64 _elements = ((L + 63) / 64);
    uint64 _values[_elements]{};

  public:
    static inline constexpr uint64 capacity() { return L; }

    inline bit get(uint64 index) const
    {
      return (_values[(index >> 6) & (_elements - 1)] >> (index & 63)) & 1ULL;
    }

    inline void set(uint64 index, bit value)
    {
      const uint64 pos = (index >> 6) & (_elements - 1);
      const uint64 mask = 1ULL << (index & 63);
      const uint64 bitv = static_cast<uint64>(static_cast<bool>(value)) << (index & 63);
      _values[pos] = (_values[pos] & ~mask) | bitv;
    }

    inline void setAll(bit value)
    {
      const uint64 setValue = value ? 0xffffffffffffffffULL : 0ULL;
      for (uint64 i = 0; i < _elements; ++i) _values[i] = setValue;
    }
  };

  template <typename T, uint64 L>
  struct Array
  {
  private:
    static_assert(L && !(L & (L - 1)), "The capacity of the array must be 2^N.");
    T _values[L]{};

  public:
    static inline constexpr uint64 capacity() { return L; }

    inline const T& get(uint64 index) const
    {
      return _values[index & (L - 1)];
    }

    inline void set(uint64 index, const T& value)
    {
      _values[index & (L - 1)] = value;
    }

    inline const T* data() const { return _values; }
    inline T* data() { return _values; }
  };

  template <typename KeyT>
  struct HashFunction
  {
    static uint64 hash(const KeyT& key)
    {
      // Placeholder hash for unsupported key types in this migration tool.
      // We only rely on explicit specializations below for actual map writes.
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

  template <>
  struct HashFunction<id>
  {
    static uint64 hash(const id& key)
    {
      // qpi_hash_map_impl.h specializes id/m256i hash to first 8 bytes.
      return key._0;
    }
  };

  template <>
  struct HashFunction<uint32>
  {
    static uint64 hash(const uint32& key)
    {
      // We do not rely on uint32 hashing for migration logic.
      // This exists only to keep template code complete.
      uint64 v = key;
      v ^= v >> 33;
      v *= 0xff51afd7ed558ccdULL;
      v ^= v >> 33;
      v *= 0xc4ceb9fe1a85ec53ULL;
      v ^= v >> 33;
      return v;
    }
  };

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

    inline uint64 slotState(uint64 index) const
    {
      return (_occupationFlags[index >> 5] >> ((index & 31ULL) << 1ULL)) & stateMask;
    }

    inline void setSlotState(uint64 index, uint64 state)
    {
      const uint64 shift = ((index & 31ULL) << 1ULL);
      uint64& word = _occupationFlags[index >> 5];
      word = (word & ~(stateMask << shift)) | ((state & stateMask) << shift);
    }

  public:
    inline bool contains(const KeyT& key) const
    {
      return getElementIndex(key) != -1;
    }

    inline bool get(const KeyT& key, ValueT& value) const
    {
      const sint64 idx = getElementIndex(key);
      if (idx < 0) return false;
      value = _elements[static_cast<std::size_t>(idx)].value;
      return true;
    }

    inline bool replace(const KeyT& key, const ValueT& value)
    {
      const sint64 idx = getElementIndex(key);
      if (idx < 0) return false;
      _elements[static_cast<std::size_t>(idx)].value = value;
      return true;
    }

    inline sint64 set(const KeyT& key, const ValueT& value)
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

    inline sint64 getElementIndex(const KeyT& key) const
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

    inline bool occupiedAt(uint64 index) const
    {
      return slotState(index) == 1;
    }

    inline const KeyT& keyAt(uint64 index) const
    {
      return _elements[index & (L - 1)].key;
    }

    inline const ValueT& valueAt(uint64 index) const
    {
      return _elements[index & (L - 1)].value;
    }
  };

  template <typename KeyT, uint64 L, typename HashFunc = HashFunction<KeyT>>
  struct HashSet
  {
    static_assert(L && !(L & (L - 1)), "HashSet capacity must be 2^N");

    KeyT _keys[L]{};
    uint64 _occupationFlags[(L * 2 + 63) / 64]{};
    uint64 _population{};
    uint64 _markRemovalCounter{};
  };
}
