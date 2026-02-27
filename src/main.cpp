#include "qraffle_old.hpp"
#include "qraffle_new.hpp"
#include "io.hpp"

#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <utility>

namespace fs = std::filesystem;

static void usage(const char* argv0)
{
    std::cerr
        << "Usage:\n"
        << "  " << argv0 << " <OLD_STATE_FILE> <NEW_STATE_FILE> [--dao-members=zero|current|N]\n"
        << "  " << argv0 << " --print-layout\n\n"
        << "Notes:\n"
        << "  - This migrator ONLY changes the QRaffle state layout for the QuRaffles array by\n"
        << "    expanding each QuRaffleInfo element with the new field numberOfDaoMembers.\n"
        << "  - All bytes after the QuRaffles array are copied verbatim, but shifted to the new offset.\n";
}

static void print_layout()
{
    using OldInfo = qraffle_old::QuRaffleInfo;
    using NewInfo = qraffle_new::QuRaffleInfo;

    constexpr std::size_t offOld = offsetof(qraffle_old::State, QuRaffles);
    constexpr std::size_t offNew = offsetof(qraffle_new::State, QuRaffles);

    constexpr std::size_t szOldInfo = sizeof(OldInfo);
    constexpr std::size_t szNewInfo = sizeof(NewInfo);

    constexpr std::size_t szOldArr  = sizeof(decltype(std::declval<qraffle_old::State>().QuRaffles));
    constexpr std::size_t szNewArr  = sizeof(decltype(std::declval<qraffle_new::State>().QuRaffles));

    constexpr std::size_t tailOld = offOld + szOldArr;
    constexpr std::size_t tailNew = offNew + szNewArr;

    std::cout << "QRaffle layout (compile-time):\n";
    std::cout << "  sizeof(old::QuRaffleInfo) = " << szOldInfo << "\n";
    std::cout << "  sizeof(new::QuRaffleInfo) = " << szNewInfo << "\n";
    std::cout << "  delta per epoch entry      = " << (szNewInfo - szOldInfo) << "\n";
    std::cout << "  QRAFFLE_MAX_EPOCH           = " << qraffle_new::QRAFFLE_MAX_EPOCH << "\n";
    std::cout << "  QuRaffles offset old/new    = " << offOld << " / " << offNew << "\n";
    std::cout << "  QuRaffles size old/new      = " << szOldArr << " / " << szNewArr << "\n";
    std::cout << "  tail start old/new          = " << tailOld << " / " << tailNew << "\n";
    std::cout << "  state size old/new          = " << sizeof(qraffle_old::State) << " / " << sizeof(qraffle_new::State) << "\n";
    std::cout << "  output size delta           = " << (sizeof(qraffle_new::State) - sizeof(qraffle_old::State)) << "\n";
}

static std::uint32_t parse_dao_members_arg(const std::string& s,
                                           const std::string& in_path)
{
    // --dao-members=zero
    if (s == "zero") return 0;

    // --dao-members=current -> use registers HashMap _population from input file.
    if (s == "current")
    {
        using RegMap = qpi_min::HashMap<qpi_min::id, qpi_min::uint8, qraffle_old::QRAFFLE_MAX_MEMBER>;
        constexpr std::uint64_t offPopulation =
            static_cast<std::uint64_t>(offsetof(qraffle_old::State, registers)) +
            static_cast<std::uint64_t>(offsetof(RegMap, _population));

        const std::uint64_t pop = io::read_u64_at(in_path, offPopulation);
        if (pop > 0xFFFFFFFFull)
            throw std::runtime_error("registers.population() too large to fit into uint32");
        return static_cast<std::uint32_t>(pop);
    }

    // otherwise parse as integer
    std::uint64_t v = 0;
    try {
        size_t idx = 0;
        v = std::stoull(s, &idx, 10);
        if (idx != s.size()) throw std::runtime_error("not a pure integer");
    } catch (...) {
        throw std::runtime_error("Invalid --dao-members value: " + s);
    }
    if (v > 0xFFFFFFFFull)
        throw std::runtime_error("--dao-members value too large for uint32");
    return static_cast<std::uint32_t>(v);
}

int main(int argc, char** argv)
{
    try
    {
        if (argc == 2 && std::string(argv[1]) == "--print-layout")
        {
            print_layout();
            return 0;
        }

        if (argc < 3)
        {
            usage(argv[0]);
            return 2;
        }

        const std::string in_path  = argv[1];
        const std::string out_path = argv[2];

        std::uint32_t dao_members_default = 0;
        if (argc >= 4)
        {
            const std::string opt = argv[3];
            const std::string prefix = "--dao-members=";
            if (opt.rfind(prefix, 0) != 0)
                throw std::runtime_error("Unknown option: " + opt);

            dao_members_default = parse_dao_members_arg(opt.substr(prefix.size()), in_path);
        }

        // Compile-time layout sanity
        constexpr std::size_t offOld = offsetof(qraffle_old::State, QuRaffles);
        constexpr std::size_t offNew = offsetof(qraffle_new::State, QuRaffles);
        static_assert(offOld == offNew, "QuRaffles offset should not change when only the element grew");

        constexpr std::size_t oldArrSize = sizeof(decltype(std::declval<qraffle_old::State>().QuRaffles));
        constexpr std::size_t newArrSize = sizeof(decltype(std::declval<qraffle_new::State>().QuRaffles));
        (void)newArrSize;
        constexpr std::size_t tailOld    = offOld + oldArrSize;

        std::ifstream in(in_path, std::ios::binary);
        if (!in) throw std::runtime_error("Failed to open input file: " + in_path);

        std::ofstream out(out_path, std::ios::binary | std::ios::trunc);
        if (!out) throw std::runtime_error("Failed to open output file: " + out_path);

        const std::uint64_t in_size = io::file_size(in);
        const std::uint64_t expected_in_size = static_cast<std::uint64_t>(sizeof(qraffle_old::State));
        if (in_size != expected_in_size)
        {
            std::cerr << "WARNING: input file size (" << in_size << ") != sizeof(old::State) ("
                      << expected_in_size << ").\n"
                      << "         If this is NOT the raw QRaffle state blob, abort and re-check.\n";
            return 3;
        }

        std::cout << "Input:  " << in_path  << " (" << in_size << " bytes)\n";
        std::cout << "Output: " << out_path << "\n";
        std::cout << "dao_members_default = " << dao_members_default << "\n";

        // 1) Copy prefix (everything before QuRaffles)
        in.seekg(0, std::ios::beg);
        io::copy_exact(in, out, offOld);

        // 2) Convert QuRaffles entries one-by-one (streaming)
        using OldInfo = qraffle_old::QuRaffleInfo;
        using NewInfo = qraffle_new::QuRaffleInfo;

        OldInfo oldInfo{};
        NewInfo newInfo{};

        for (std::uint32_t i = 0; i < qraffle_old::QRAFFLE_MAX_EPOCH; ++i)
        {
            io::read_exact(in, &oldInfo, sizeof(oldInfo));
            std::memset(&newInfo, 0, sizeof(newInfo));
            std::memcpy(&newInfo, &oldInfo, sizeof(oldInfo));
            newInfo.numberOfDaoMembers = dao_members_default;
            io::write_exact(out, &newInfo, sizeof(newInfo));
        }

        // 3) Copy tail verbatim (everything after old QuRaffles array)
        const std::uint64_t tail_bytes = in_size - static_cast<std::uint64_t>(tailOld);
        io::copy_exact(in, out, tail_bytes);

        out.flush();
        if (!out) throw std::runtime_error("Failed to flush output");

        // Validate output size
        const std::uint64_t expected_out_size = static_cast<std::uint64_t>(sizeof(qraffle_new::State));
        const std::uint64_t out_size = fs::file_size(out_path);

        std::cout << "Done.\n";
        std::cout << "Expected output size: " << expected_out_size << "\n";
        std::cout << "Actual output size:   " << out_size << "\n";

        if (out_size != expected_out_size)
        {
            std::cerr << "ERROR: output file size mismatch.\n";
            return 4;
        }

        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << "ERROR: " << e.what() << "\n";
        return 1;
    }
}