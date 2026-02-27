#pragma once
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace io {

    inline std::uint64_t file_size(std::ifstream& in)
    {
        const auto cur = in.tellg();
        in.seekg(0, std::ios::end);
        const auto end = in.tellg();
        in.seekg(cur, std::ios::beg);
        return static_cast<std::uint64_t>(end);
    }

    inline void copy_exact(std::ifstream& in, std::ofstream& out, std::uint64_t n)
    {
        std::vector<char> buf;
        buf.resize(1u << 20); // 1 MiB
        while (n > 0)
        {
            const std::uint64_t chunk = (n < buf.size()) ? n : static_cast<std::uint64_t>(buf.size());
            in.read(buf.data(), static_cast<std::streamsize>(chunk));
            if (in.gcount() != static_cast<std::streamsize>(chunk))
                throw std::runtime_error("Unexpected EOF while copying");
            out.write(buf.data(), static_cast<std::streamsize>(chunk));
            if (!out)
                throw std::runtime_error("Write error while copying");
            n -= chunk;
        }
    }

    inline void read_exact(std::ifstream& in, void* dst, std::size_t n)
    {
        in.read(reinterpret_cast<char*>(dst), static_cast<std::streamsize>(n));
        if (in.gcount() != static_cast<std::streamsize>(n))
            throw std::runtime_error("Unexpected EOF while reading");
    }

    inline void write_exact(std::ofstream& out, const void* src, std::size_t n)
    {
        out.write(reinterpret_cast<const char*>(src), static_cast<std::streamsize>(n));
        if (!out)
            throw std::runtime_error("Write error while writing");
    }

    inline std::uint64_t read_u64_at(const std::string& path, std::uint64_t offset)
    {
        std::ifstream in(path, std::ios::binary);
        if (!in) throw std::runtime_error("Failed to open input file: " + path);
        in.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
        std::uint64_t v = 0;
        read_exact(in, &v, sizeof(v));
        return v;
    }

}