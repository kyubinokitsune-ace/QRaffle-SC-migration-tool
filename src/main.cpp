#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "qraffle_state_old.hpp"
#include "qraffle_state_new.hpp"

namespace fs = std::filesystem;

namespace
{
  using qraffle::StateOld;
  using qraffle::StateNew;
  using qraffle::QuRaffleInfoOld;
  using qraffle::QuRaffleInfoNew;
  using qraffle::QRAFFLE_MAX_EPOCH;

  constexpr std::size_t kOldStateSize = sizeof(StateOld);
  constexpr std::size_t kNewStateSize = sizeof(StateNew);

  constexpr std::size_t kOffsetQuRafflesOld = offsetof(StateOld, QuRaffles);
  constexpr std::size_t kOffsetQuRafflesNew = offsetof(StateNew, QuRaffles);
  static_assert(kOffsetQuRafflesOld == kOffsetQuRafflesNew, "QuRaffles offset must match");

  constexpr std::size_t kOldElemSize = sizeof(QuRaffleInfoOld);
  constexpr std::size_t kNewElemSize = sizeof(QuRaffleInfoNew);
  static_assert(kOldElemSize == 56, "Unexpected old element size");
  static_assert(kNewElemSize == 64, "Unexpected new element size");

  constexpr std::size_t kCount = static_cast<std::size_t>(QRAFFLE_MAX_EPOCH);
  constexpr std::size_t kOldQuRafflesBytes = kCount * kOldElemSize;
  constexpr std::size_t kNewQuRafflesBytes = kCount * kNewElemSize;

  constexpr std::size_t kOldAfterQuRaffles = kOffsetQuRafflesOld + kOldQuRafflesBytes;
  constexpr std::size_t kNewAfterQuRaffles = kOffsetQuRafflesNew + kNewQuRafflesBytes;

  static_assert(kOldAfterQuRaffles <= kOldStateSize, "Old QuRaffles region must be inside old state");
  static_assert(kNewAfterQuRaffles <= kNewStateSize, "New QuRaffles region must be inside new state");

  static_assert(
    kOldStateSize + (kCount * (kNewElemSize - kOldElemSize)) == kNewStateSize,
    "New state size must equal old + delta"
  );

  constexpr std::size_t kOffsetNumberOfRegisters = offsetof(StateOld, numberOfRegisters);
  static_assert(kOffsetNumberOfRegisters + sizeof(std::uint32_t) <= kOldStateSize);

  [[noreturn]] void die(const std::string& msg)
  {
    throw std::runtime_error(msg);
  }

  std::uint64_t file_size_u64(const fs::path& p)
  {
    std::error_code ec;
    const auto sz = fs::file_size(p, ec);
    if (ec) die("Failed to stat file: " + p.string() + " (" + ec.message() + ")");
    return static_cast<std::uint64_t>(sz);
  }

  void copy_exact(std::ifstream& in, std::ofstream& out, std::uint64_t bytes)
  {
    static constexpr std::size_t kBuf = 8 * 1024 * 1024;
    std::vector<char> buf;
    buf.resize(kBuf);

    std::uint64_t remaining = bytes;
    while (remaining > 0)
    {
      const std::size_t chunk = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, kBuf));
      in.read(buf.data(), static_cast<std::streamsize>(chunk));
      if (in.gcount() != static_cast<std::streamsize>(chunk))
        die("Unexpected EOF while copying");
      out.write(buf.data(), static_cast<std::streamsize>(chunk));
      if (!out) die("Write failed while copying");
      remaining -= chunk;
    }
  }

  std::uint32_t read_u32_at(std::ifstream& in, std::uint64_t offset)
  {
    in.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
    if (!in) die("Seek failed");
    std::uint32_t v = 0;
    in.read(reinterpret_cast<char*>(&v), sizeof(v));
    if (in.gcount() != static_cast<std::streamsize>(sizeof(v)))
      die("Failed to read u32 at offset");
    return v;
  }

  void write_u32_le(std::uint8_t* dst, std::uint32_t v)
  {
    // Qubic uses little-endian on x86_64.
    dst[0] = static_cast<std::uint8_t>(v & 0xFFu);
    dst[1] = static_cast<std::uint8_t>((v >> 8) & 0xFFu);
    dst[2] = static_cast<std::uint8_t>((v >> 16) & 0xFFu);
    dst[3] = static_cast<std::uint8_t>((v >> 24) & 0xFFu);
  }

  void print_usage(const char* argv0)
  {
    std::cerr
      << "Usage:\n"
      << "  " << argv0 << " <contract0019.<epoch> (OLD)> <contract0019.<epoch> (NEW)> [--init-dao=zero|current]\n\n"
      << "Notes:\n"
      << "  - Input must be the QRaffle state file BEFORE the layout change (old QRaffle.h).\n"
      << "  - Output will be a QRaffle state file compatible with the NEW layout.\n"
      << "  - --init-dao=current writes current numberOfRegisters into every QuRaffles[i].numberOfDaoMembers.\n"
      << "    This is NOT historically correct, but can be useful if you only care about post-migration epochs.\n";
  }

  enum class DaoInitMode { Zero, Current };

  DaoInitMode parse_init_mode(int argc, char** argv)
  {
    for (int i = 3; i < argc; ++i)
    {
      const std::string a(argv[i]);
      if (a == "--init-dao=zero") return DaoInitMode::Zero;
      if (a == "--init-dao=current") return DaoInitMode::Current;
      die("Unknown argument: " + a);
    }
    return DaoInitMode::Zero;
  }
}

int main(int argc, char** argv)
{
  try
  {
    if (argc < 3)
    {
      print_usage(argv[0]);
      return 2;
    }

    const fs::path inPath(argv[1]);
    const fs::path outPath(argv[2]);
    const DaoInitMode initMode = parse_init_mode(argc, argv);

    if (!fs::exists(inPath)) die("Input not found: " + inPath.string());

    const auto inSize = file_size_u64(inPath);
    if (inSize != kOldStateSize)
    {
      die(
        "Input file size mismatch.\n"
        "  got      = " + std::to_string(inSize) + " bytes\n"
        "  expected = " + std::to_string(kOldStateSize) + " bytes\n\n"
        "This usually means you're pointing at the wrong contract file, wrong epoch, or wrong layout."
      );
    }

    if (fs::exists(outPath))
    {
      die("Refusing to overwrite existing output file: " + outPath.string());
    }

    std::ifstream in(inPath, std::ios::binary);
    if (!in) die("Failed to open input: " + inPath.string());

    std::ofstream out(outPath, std::ios::binary | std::ios::trunc);
    if (!out) die("Failed to open output: " + outPath.string());

    std::uint32_t currentRegisters = 0;
    if (initMode == DaoInitMode::Current)
    {
      currentRegisters = read_u32_at(in, kOffsetNumberOfRegisters);
      // restore cursor to start
      in.clear();
      in.seekg(0, std::ios::beg);
    }

    std::cout << "QRaffle state migrator (contract index 19)\n";
    std::cout << "Input : " << inPath << " (" << inSize << " bytes)\n";
    std::cout << "Output: " << outPath << " (" << kNewStateSize << " bytes)\n";
    std::cout << "QuRaffles offset: " << kOffsetQuRafflesOld << "\n";
    std::cout << "QuRaffles elem old/new: " << kOldElemSize << " -> " << kNewElemSize << "\n";
    std::cout << "Init mode: " << (initMode == DaoInitMode::Zero ? "zero" : "current")
              << (initMode == DaoInitMode::Current ? (" (" + std::to_string(currentRegisters) + ")") : "")
              << "\n\n";

    // 1) Copy prefix (everything before QuRaffles)
    copy_exact(in, out, kOffsetQuRafflesOld);

    // 2) Convert QuRaffles array
    // Ensure stream positions are correct
    if (static_cast<std::uint64_t>(in.tellg()) != kOffsetQuRafflesOld) die("Internal error: input cursor mismatch before QuRaffles");

    // Chunked conversion to avoid large allocations
    const std::size_t elemsPerChunk = 4096;
    std::vector<std::uint8_t> oldBuf;
    std::vector<std::uint8_t> newBuf;
    oldBuf.resize(elemsPerChunk * kOldElemSize);
    newBuf.resize(elemsPerChunk * kNewElemSize);

    std::size_t processed = 0;
    while (processed < kCount)
    {
      const std::size_t n = std::min(elemsPerChunk, kCount - processed);
      const std::size_t oldBytes = n * kOldElemSize;
      const std::size_t newBytes = n * kNewElemSize;

      in.read(reinterpret_cast<char*>(oldBuf.data()), static_cast<std::streamsize>(oldBytes));
      if (in.gcount() != static_cast<std::streamsize>(oldBytes)) die("Unexpected EOF inside QuRaffles");

      // Expand each element: [56 old bytes] + [dao_members u32] + [padding u32]
      std::uint8_t* dst = newBuf.data();
      const std::uint8_t* src = oldBuf.data();
      for (std::size_t i = 0; i < n; ++i)
      {
        std::memcpy(dst, src, kOldElemSize);
        const std::uint32_t dao = (initMode == DaoInitMode::Current) ? currentRegisters : 0u;
        write_u32_le(dst + kOldElemSize, dao);
        write_u32_le(dst + kOldElemSize + 4, 0u); // padding to keep deterministic bytes

        src += kOldElemSize;
        dst += kNewElemSize;
      }

      out.write(reinterpret_cast<const char*>(newBuf.data()), static_cast<std::streamsize>(newBytes));
      if (!out) die("Write failed inside QuRaffles");

      processed += n;

      if ((processed % (4096 * 4)) == 0)
      {
        std::cout << "  migrated " << processed << "/" << kCount << " QuRaffles entries\n";
      }
    }

    // 3) Copy suffix (everything after QuRaffles)
    const std::uint64_t tailBytes = static_cast<std::uint64_t>(kOldStateSize) - static_cast<std::uint64_t>(kOldAfterQuRaffles);

    // Verify input cursor
    const auto inPos = static_cast<std::uint64_t>(in.tellg());
    if (inPos != static_cast<std::uint64_t>(kOldAfterQuRaffles))
      die("Internal error: input cursor mismatch after QuRaffles (" + std::to_string(inPos) + ")");

    copy_exact(in, out, tailBytes);

    out.flush();
    if (!out) die("Flush failed");

    const auto outSize = file_size_u64(outPath);
    if (outSize != kNewStateSize)
      die("Output size mismatch after write: got " + std::to_string(outSize) + ", expected " + std::to_string(kNewStateSize));

    std::cout << "\n✅ Done. Output file size verified.\n";
    std::cout << "Next: replace contract0019.<epoch> with the migrated output on your QUBIC boot disk before booting the new binary.\n";

    return 0;
  }
  catch (const std::exception& e)
  {
    std::cerr << "\n❌ " << e.what() << "\n";
    return 1;
  }
}
