#include "Wav.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace rotogate::render
{

namespace
{

uint16_t readU16LE(const uint8_t* p)
{
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t readU32LE(const uint8_t* p)
{
    return static_cast<uint32_t>(p[0])
         | (static_cast<uint32_t>(p[1]) << 8)
         | (static_cast<uint32_t>(p[2]) << 16)
         | (static_cast<uint32_t>(p[3]) << 24);
}

void writeU16LE(std::ofstream& f, uint16_t v)
{
    const uint8_t b[2] = { static_cast<uint8_t>(v & 0xff), static_cast<uint8_t>((v >> 8) & 0xff) };
    f.write(reinterpret_cast<const char*>(b), 2);
}

void writeU32LE(std::ofstream& f, uint32_t v)
{
    const uint8_t b[4] = {
        static_cast<uint8_t>(v & 0xff),
        static_cast<uint8_t>((v >> 8) & 0xff),
        static_cast<uint8_t>((v >> 16) & 0xff),
        static_cast<uint8_t>((v >> 24) & 0xff)
    };
    f.write(reinterpret_cast<const char*>(b), 4);
}

} // namespace

bool readWavFile(const std::string& path, StereoBuffer& out, std::string& error)
{
    std::ifstream f(path, std::ios::binary);
    if (!f)
    {
        error = "Input file not found: " + path;
        return false;
    }

    uint8_t header[12]{};
    f.read(reinterpret_cast<char*>(header), 12);
    if (!f || std::memcmp(header, "RIFF", 4) != 0 || std::memcmp(header + 8, "WAVE", 4) != 0)
    {
        error = "Not a valid RIFF/WAVE file: " + path;
        return false;
    }

    uint16_t audioFormat = 0;
    uint16_t numChannels = 0;
    uint32_t sampleRate = 0;
    uint16_t bitsPerSample = 0;
    std::vector<uint8_t> dataChunk;

    while (f)
    {
        uint8_t chHdr[8]{};
        f.read(reinterpret_cast<char*>(chHdr), 8);
        if (!f)
            break;
        const uint32_t chunkSize = readU32LE(chHdr + 4);

        if (std::memcmp(chHdr, "fmt ", 4) == 0 && chunkSize >= 16)
        {
            std::vector<uint8_t> fmt(chunkSize);
            f.read(reinterpret_cast<char*>(fmt.data()), static_cast<std::streamsize>(chunkSize));
            audioFormat = readU16LE(fmt.data() + 0);
            numChannels = readU16LE(fmt.data() + 2);
            sampleRate = readU32LE(fmt.data() + 4);
            bitsPerSample = readU16LE(fmt.data() + 14);
        }
        else if (std::memcmp(chHdr, "data", 4) == 0)
        {
            dataChunk.resize(chunkSize);
            f.read(reinterpret_cast<char*>(dataChunk.data()), static_cast<std::streamsize>(chunkSize));
        }
        else
        {
            f.seekg(static_cast<std::streamoff>(chunkSize), std::ios::cur);
        }
        if (chunkSize & 1u)
            f.seekg(1, std::ios::cur);
    }

    if (numChannels == 0 || sampleRate == 0 || dataChunk.empty())
    {
        error = "Incomplete WAV file: " + path;
        return false;
    }

    const size_t bytesPerSample = bitsPerSample / 8;
    if (bytesPerSample == 0)
    {
        error = "Unsupported bit depth in WAV file.";
        return false;
    }
    const size_t frameBytes = bytesPerSample * numChannels;
    const size_t numFrames = dataChunk.size() / frameBytes;

    out.sampleRate = static_cast<double>(sampleRate);
    out.left.assign(numFrames, 0.0f);
    out.right.assign(numFrames, 0.0f);

    auto decodeSample = [&](const uint8_t* ptr) -> float {
        if (audioFormat == 3 && bitsPerSample == 32)
        {
            float v = 0.0f;
            std::memcpy(&v, ptr, 4);
            return v;
        }
        if (bitsPerSample == 16)
        {
            const int16_t s = static_cast<int16_t>(readU16LE(ptr));
            return static_cast<float>(s) / 32768.0f;
        }
        if (bitsPerSample == 24)
        {
            int32_t s = (static_cast<int32_t>(ptr[0]))
                      | (static_cast<int32_t>(ptr[1]) << 8)
                      | (static_cast<int32_t>(ptr[2]) << 16);
            if (s & 0x800000)
                s |= ~0xFFFFFF;
            return static_cast<float>(s) / 8388608.0f;
        }
        if (bitsPerSample == 32)
        {
            const int32_t s = static_cast<int32_t>(readU32LE(ptr));
            return static_cast<float>(s) / 2147483648.0f;
        }
        return 0.0f;
    };

    for (size_t i = 0; i < numFrames; ++i)
    {
        const uint8_t* frame = dataChunk.data() + i * frameBytes;
        const float l = decodeSample(frame);
        const float r = (numChannels > 1) ? decodeSample(frame + bytesPerSample) : l;
        out.left[i] = l;
        out.right[i] = r;
    }

    return true;
}

bool writeWavFile(const std::string& path, const StereoBuffer& buf, int bitsPerSample, std::string& error)
{
    const std::filesystem::path p(path);
    if (p.has_parent_path())
        std::filesystem::create_directories(p.parent_path());

    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f)
    {
        error = "Failed to create output file: " + path;
        return false;
    }

    const int bps = (bitsPerSample == 16 || bitsPerSample == 24) ? bitsPerSample : 24;
    const uint16_t numChannels = 2;
    const uint32_t sr = static_cast<uint32_t>(std::lround(buf.sampleRate));
    const uint16_t blockAlign = static_cast<uint16_t>(numChannels * (bps / 8));
    const uint32_t byteRate = sr * blockAlign;
    const size_t numFrames = std::min(buf.left.size(), buf.right.size());
    const uint32_t dataSize = static_cast<uint32_t>(numFrames * blockAlign);

    f.write("RIFF", 4);
    writeU32LE(f, 36u + dataSize);
    f.write("WAVE", 4);
    f.write("fmt ", 4);
    writeU32LE(f, 16u);
    writeU16LE(f, 1u); // PCM
    writeU16LE(f, numChannels);
    writeU32LE(f, sr);
    writeU32LE(f, byteRate);
    writeU16LE(f, blockAlign);
    writeU16LE(f, static_cast<uint16_t>(bps));
    f.write("data", 4);
    writeU32LE(f, dataSize);

    auto writeSample = [&](float s) {
        const float clamped = std::clamp(s, -1.0f, 1.0f);
        if (bps == 16)
        {
            const int16_t v = static_cast<int16_t>(std::lround(clamped * 32767.0f));
            writeU16LE(f, static_cast<uint16_t>(v));
        }
        else
        {
            const int32_t v = static_cast<int32_t>(std::lround(clamped * 8388607.0f));
            const uint8_t b[3] = {
                static_cast<uint8_t>(v & 0xff),
                static_cast<uint8_t>((v >> 8) & 0xff),
                static_cast<uint8_t>((v >> 16) & 0xff)
            };
            f.write(reinterpret_cast<const char*>(b), 3);
        }
    };

    for (size_t i = 0; i < numFrames; ++i)
    {
        writeSample(buf.left[i]);
        writeSample(buf.right[i]);
    }

    if (!f)
    {
        error = "Failed writing WAV file: " + path;
        return false;
    }
    return true;
}

} // namespace rotogate::render
