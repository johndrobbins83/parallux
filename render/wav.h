// Minimal WAV read/write for the render tool. Reads PCM 16/24/32 and float32,
// writes float32. Not a general-purpose library: it handles the files this
// project renders and refuses anything else loudly rather than guessing.
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace wav {

struct Audio
{
    std::vector<float> left, right;
    double sampleRate = 48000.0;
    int sourceChannels = 0;

    std::size_t frames() const { return left.size(); }
};

namespace detail {

inline bool readExact (std::FILE* f, void* dst, std::size_t n)
{
    return std::fread (dst, 1, n, f) == n;
}

inline uint32_t u32 (const unsigned char* p)
{
    return uint32_t (p[0]) | (uint32_t (p[1]) << 8) | (uint32_t (p[2]) << 16) | (uint32_t (p[3]) << 24);
}

inline uint16_t u16 (const unsigned char* p)
{
    return uint16_t (uint16_t (p[0]) | (uint16_t (p[1]) << 8));
}

} // namespace detail

// Returns an empty error string on success.
inline std::string load (const char* path, Audio& out)
{
    std::FILE* f = std::fopen (path, "rb");
    if (f == nullptr) return std::string ("cannot open ") + path;

    unsigned char hdr[12];
    if (! detail::readExact (f, hdr, 12) || std::memcmp (hdr, "RIFF", 4) != 0
        || std::memcmp (hdr + 8, "WAVE", 4) != 0)
    {
        std::fclose (f);
        return std::string (path) + " is not a RIFF/WAVE file";
    }

    int format = 0, channels = 0, bits = 0;
    double sampleRate = 0.0;
    std::vector<unsigned char> data;

    std::fseek (f, 0, SEEK_END);
    const long fileEnd = std::ftell (f);
    std::fseek (f, 12, SEEK_SET);

    while (true)
    {
        unsigned char ch[8];
        if (! detail::readExact (f, ch, 8)) break;

        const uint32_t size = detail::u32 (ch + 4);

        // A chunk that runs past the end is a damaged file. Refusing it beats
        // rendering silence, or allocating whatever the header claims.
        const bool wanted = std::memcmp (ch, "fmt ", 4) == 0 || std::memcmp (ch, "data", 4) == 0;
        if (wanted && (long long) size > (long long) fileEnd - std::ftell (f))
        {
            std::fclose (f);
            return std::string (path) + " is cut short";
        }

        if (std::memcmp (ch, "fmt ", 4) == 0)
        {
            if (size < 16) break;
            std::vector<unsigned char> fmt (size);
            if (! detail::readExact (f, fmt.data(), size)) break;
            format     = detail::u16 (fmt.data());
            channels   = detail::u16 (fmt.data() + 2);
            sampleRate = double (detail::u32 (fmt.data() + 4));
            bits       = detail::u16 (fmt.data() + 14);

            // WAVE_FORMAT_EXTENSIBLE: the real format sits in the GUID's first
            // two bytes. Without this, 24-bit files from most DAWs are refused.
            if (format == 0xFFFE && size >= 26)
                format = detail::u16 (fmt.data() + 24);
        }
        else if (std::memcmp (ch, "data", 4) == 0)
        {
            data.resize (size);
            if (! detail::readExact (f, data.data(), size)) break;
        }
        else
        {
            if (std::fseek (f, long (size + (size & 1u)), SEEK_CUR) != 0) break;
            continue;
        }

        if (size & 1u) std::fseek (f, 1, SEEK_CUR);   // chunks are word-aligned
    }

    std::fclose (f);

    if (channels < 1 || channels > 2)
        return std::string (path) + ": only mono and stereo are supported";
    if (data.empty())
        return std::string (path) + ": no audio data";

    if (bits != 16 && bits != 24 && bits != 32)
        return std::string (path) + ": unsupported bit depth " + std::to_string (bits);

    const int bytes = bits / 8;
    const std::size_t frames = data.size() / std::size_t (bytes * channels);

    out.left.assign (frames, 0.0f);
    out.right.assign (frames, 0.0f);
    out.sampleRate = sampleRate;
    out.sourceChannels = channels;

    for (std::size_t i = 0; i < frames; ++i)
    {
        for (int c = 0; c < channels; ++c)
        {
            const unsigned char* p = data.data() + (i * std::size_t (channels) + std::size_t (c)) * std::size_t (bytes);
            float v = 0.0f;

            if (format == 3 && bits == 32)            // IEEE float
            {
                std::memcpy (&v, p, 4);
            }
            else if (format == 1 && bits == 16)
            {
                v = float (int16_t (detail::u16 (p))) / 32768.0f;
            }
            else if (format == 1 && bits == 24)
            {
                int32_t s = int32_t ((uint32_t (p[0]) << 8) | (uint32_t (p[1]) << 16) | (uint32_t (p[2]) << 24));
                v = float (s >> 8) / 8388608.0f;
            }
            else if (format == 1 && bits == 32)
            {
                v = float (int32_t (detail::u32 (p))) / 2147483648.0f;
            }
            else
            {
                return std::string (path) + ": unsupported format "
                       + std::to_string (format) + " at " + std::to_string (bits) + " bits";
            }

            if (c == 0) out.left[i] = v; else out.right[i] = v;
        }

        if (channels == 1) out.right[i] = out.left[i];
    }

    return {};
}

inline std::string save (const char* path, const Audio& in)
{
    std::FILE* f = std::fopen (path, "wb");
    if (f == nullptr) return std::string ("cannot write ") + path;

    const uint32_t frames   = uint32_t (in.frames());
    const uint32_t dataSize = frames * 2u * 4u;

    auto put32 = [f] (uint32_t v)
    {
        unsigned char b[4] { (unsigned char) (v & 0xFF), (unsigned char) ((v >> 8) & 0xFF),
                             (unsigned char) ((v >> 16) & 0xFF), (unsigned char) ((v >> 24) & 0xFF) };
        std::fwrite (b, 1, 4, f);
    };
    auto put16 = [f] (uint16_t v)
    {
        unsigned char b[2] { (unsigned char) (v & 0xFF), (unsigned char) ((v >> 8) & 0xFF) };
        std::fwrite (b, 1, 2, f);
    };

    std::fwrite ("RIFF", 1, 4, f);  put32 (36u + dataSize);  std::fwrite ("WAVE", 1, 4, f);
    std::fwrite ("fmt ", 1, 4, f);  put32 (16u);
    put16 (3);                                  // IEEE float
    put16 (2);                                  // stereo
    put32 (uint32_t (in.sampleRate));
    put32 (uint32_t (in.sampleRate) * 2u * 4u); // byte rate
    put16 (8);                                  // block align
    put16 (32);                                 // bits
    std::fwrite ("data", 1, 4, f);  put32 (dataSize);

    for (std::size_t i = 0; i < in.frames(); ++i)
    {
        const float l = in.left[i], r = in.right[i];
        std::fwrite (&l, 4, 1, f);
        std::fwrite (&r, 4, 1, f);
    }

    std::fclose (f);
    return {};
}

} // namespace wav
