#include "Synth.h"
#include "Wav.h"
#include "core/ParamDefs.h"
#include "core/Presets.h"
#include "core/RotoGateEngine.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using namespace rotogate;

namespace
{

struct AutoEvent
{
    double timeSec = 0.0;
    std::string paramId;
    float value = 0.0f;
};

void printUsage()
{
    std::cout << "Usage: rotogate_render (--in file.wav | --synth organ|farfisa|sine:<hz>|noise|bursts)\n"
              << "                       --out out.wav [--seconds 16] [--sr 48000] [--block 512]\n"
              << "                       [--bpm 120] [--playing 1] [--start-ppq 0]\n"
              << "                       [--preset \"Name\"] [--set param=value]...\n"
              << "                       [--auto \"time:param=value\"]... [--dry]\n"
              << "                       [--list-params] [--list-presets]\n";
}

bool parseParamAssign(const std::string& expr, std::string& id, float& val)
{
    const auto eq = expr.find('=');
    if (eq == std::string::npos || eq == 0 || eq + 1 >= expr.size())
        return false;
    id = expr.substr(0, eq);
    val = static_cast<float>(std::atof(expr.substr(eq + 1).c_str()));
    return true;
}

bool parseAutoEvent(const std::string& expr, AutoEvent& ev)
{
    const auto colon = expr.find(':');
    if (colon == std::string::npos || colon == 0 || colon + 1 >= expr.size())
        return false;
    ev.timeSec = std::atof(expr.substr(0, colon).c_str());
    return parseParamAssign(expr.substr(colon + 1), ev.paramId, ev.value);
}

} // namespace

int main(int argc, char** argv)
{
    std::string inPath;
    std::string synthSpec;
    std::string outPath;
    std::string presetName;
    double seconds = 16.0;
    double sampleRate = 48000.0;
    int blockSize = 512;
    double bpm = 120.0;
    bool playing = true;
    double startPpq = 0.0;
    bool dryOnly = false;
    std::vector<std::pair<std::string, float>> overrides;
    std::vector<AutoEvent> autoEvents;

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        auto nextArg = [&]() -> std::string {
            return (i + 1 < argc) ? std::string(argv[++i]) : std::string();
        };

        if (arg == "--list-params")
        {
            for (const auto& def : getParamDefs())
            {
                std::cout << def.id << " [" << def.minVal << " .. " << def.maxVal
                          << "] default=" << def.defaultVal;
                if (def.unit && def.unit[0] != '\0')
                    std::cout << " " << def.unit;
                std::cout << "  (" << def.name << ")\n";
            }
            return 0;
        }
        else if (arg == "--list-presets")
        {
            for (int p = 0; p < getNumFactoryPresets(); ++p)
            {
                const auto& pr = getFactoryPresets()[static_cast<size_t>(p)];
                std::cout << (p + 1) << ". " << pr.name << " - " << pr.description << "\n";
            }
            return 0;
        }
        else if (arg == "--help" || arg == "-h") { printUsage(); return 0; }
        else if (arg == "--in") inPath = nextArg();
        else if (arg == "--synth") synthSpec = nextArg();
        else if (arg == "--out") outPath = nextArg();
        else if (arg == "--seconds") seconds = std::atof(nextArg().c_str());
        else if (arg == "--sr") sampleRate = std::atof(nextArg().c_str());
        else if (arg == "--block") blockSize = std::max(1, std::atoi(nextArg().c_str()));
        else if (arg == "--bpm") bpm = std::atof(nextArg().c_str());
        else if (arg == "--playing") playing = (std::atoi(nextArg().c_str()) != 0);
        else if (arg == "--start-ppq") startPpq = std::atof(nextArg().c_str());
        else if (arg == "--preset") presetName = nextArg();
        else if (arg == "--dry") dryOnly = true;
        else if (arg == "--set")
        {
            std::string id;
            float val = 0.0f;
            if (!parseParamAssign(nextArg(), id, val))
            {
                std::cerr << "Invalid --set format (expected param=value)\n";
                return 1;
            }
            overrides.emplace_back(id, val);
        }
        else if (arg == "--auto")
        {
            AutoEvent ev;
            if (!parseAutoEvent(nextArg(), ev))
            {
                std::cerr << "Invalid --auto format (expected time:param=value)\n";
                return 1;
            }
            autoEvents.push_back(ev);
        }
        else
        {
            std::cerr << "Unknown argument: " << arg << "\n";
            printUsage();
            return 1;
        }
    }

    if (outPath.empty() || (inPath.empty() && synthSpec.empty()))
    {
        printUsage();
        return 1;
    }

    render::StereoBuffer buf;
    if (!inPath.empty())
    {
        std::string err;
        if (!render::readWavFile(inPath, buf, err))
        {
            std::cerr << err << "\n";
            return 1;
        }
        sampleRate = buf.sampleRate;
    }
    else
    {
        buf = render::generateSynth(synthSpec, seconds, sampleRate, bpm);
    }

    if (!dryOnly)
    {
        EngineParams params;
        if (!presetName.empty())
        {
            const auto& presets = getFactoryPresets();
            bool found = false;
            for (int idx = 0; idx < static_cast<int>(presets.size()); ++idx)
            {
                if (presetName == presets[static_cast<size_t>(idx)].name)
                {
                    params = buildPresetParams(idx);
                    found = true;
                    break;
                }
            }
            if (!found)
            {
                std::cerr << "Preset not found: " << presetName << "\n";
                return 1;
            }
        }

        for (const auto& [id, val] : overrides)
        {
            if (!setParamById(params, id, val))
            {
                std::cerr << "Unknown parameter ID: " << id << "\n";
                return 1;
            }
        }

        std::sort(autoEvents.begin(), autoEvents.end(),
                  [](const AutoEvent& a, const AutoEvent& b) { return a.timeSec < b.timeSec; });

        RotoGateEngine engine;
        engine.prepare(sampleRate, blockSize);

        TransportInfo tr;
        tr.bpm = bpm;
        tr.bpmValid = true;
        tr.ppq = startPpq;
        tr.ppqValid = true;
        tr.isPlaying = playing;

        const int total = static_cast<int>(buf.left.size());
        size_t nextEv = 0;
        for (int pos = 0; pos < total; pos += blockSize)
        {
            const double curTime = static_cast<double>(pos) / sampleRate;
            while (nextEv < autoEvents.size() && autoEvents[nextEv].timeSec <= curTime)
            {
                if (!setParamById(params, autoEvents[nextEv].paramId, autoEvents[nextEv].value))
                {
                    std::cerr << "Unknown parameter ID in --auto: " << autoEvents[nextEv].paramId << "\n";
                    return 1;
                }
                ++nextEv;
            }

            const int n = std::min(blockSize, total - pos);
            engine.processBlock(buf.left.data() + pos, buf.right.data() + pos, nullptr, nullptr, n, params, tr);
            if (playing)
                tr.ppq += (bpm / 60.0) * (static_cast<double>(n) / sampleRate);
        }
    }

    std::string err;
    if (!render::writeWavFile(outPath, buf, 24, err))
    {
        std::cerr << err << "\n";
        return 1;
    }

    std::cout << "Wrote " << outPath << " (" << (static_cast<double>(buf.left.size()) / buf.sampleRate)
              << " s @ " << buf.sampleRate << " Hz)\n";
    return 0;
}
