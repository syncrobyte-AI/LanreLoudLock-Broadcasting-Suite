#pragma once
#include "Types.h"
#include <string>
#include <sstream>
#include <vector>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#define MKDIR(path) _mkdir(path)
#else
#include <sys/types.h>
#define MKDIR(path) mkdir(path, 0777)
#endif

namespace LoudLock {

struct Preset {
    std::string name;
    bool isFactory;
    ProcessingMode mode;
    float eqFreq[5];
    float eqGain[5];
    float eqQ[5];
    float compThreshold[3];
    float compRatio[3];
    float compAttack[3];
    float compRelease[3];
    float compMakeup[3];
    float deesserThreshold;
    float deesserAmount;
    float gateThreshold;
    float gateDepth;
    float nrAmount;
    float duckThreshold;
    float duckDepth;
    float satDrive;
    float satMix;
    float stereoWidth;
    float limitCeiling;
};

class PresetManager {
public:
    static std::vector<Preset> GetFactoryPresets() {
        return {
            // Church Livestream Preset
            {
                "Church Livestream", true, ProcessingMode::Auto,
                { 80.0f, 250.0f, 1000.0f, 3500.0f, 8000.0f },
                { 0.0f, -2.0f, 1.0f, 2.0f, 1.5f },
                { 0.707f, 0.707f, 1.0f, 1.0f, 0.707f },
                { -22.0f, -18.0f, -16.0f }, { 2.0f, 2.5f, 3.0f }, { 25.0f, 15.0f, 8.0f }, { 200.0f, 120.0f, 80.0f }, { 2.0f, 3.0f, 2.0f },
                -22.0f, 0.4f, -48.0f, -24.0f, 0.35f, -32.0f, -10.0f, 1.5f, 0.15f, 1.15f, -2.0f
            },
            // FM Radio Preset
            {
                "FM Radio", true, ProcessingMode::Music,
                { 80.0f, 220.0f, 1200.0f, 3200.0f, 7500.0f },
                { 1.5f, -1.0f, 1.5f, 3.0f, 2.0f },
                { 0.707f, 0.707f, 1.0f, 1.0f, 0.707f },
                { -26.0f, -22.0f, -20.0f }, { 3.0f, 4.5f, 4.0f }, { 15.0f, 8.0f, 4.0f }, { 100.0f, 70.0f, 45.0f }, { 4.0f, 4.0f, 3.0f },
                -18.0f, 0.6f, -50.0f, -30.0f, 0.20f, -35.0f, -12.0f, 3.5f, 0.35f, 1.25f, -2.0f
            },
            // Podcast Preset
            {
                "Podcast", true, ProcessingMode::Speech,
                { 85.0f, 250.0f, 900.0f, 2800.0f, 8500.0f },
                { 0.0f, -3.0f, 1.5f, 2.5f, 2.0f },
                { 0.707f, 0.707f, 1.0f, 1.0f, 0.707f },
                { -20.0f, -20.0f, -20.0f }, { 2.5f, 2.5f, 2.5f }, { 20.0f, 10.0f, 5.0f }, { 150.0f, 100.0f, 60.0f }, { 3.0f, 3.0f, 3.0f },
                -24.0f, 0.65f, -45.0f, -35.0f, 0.45f, -30.0f, -15.0f, 1.0f, 0.05f, 1.0f, -2.0f
            },
            // YouTube Preset
            {
                "YouTube", true, ProcessingMode::Auto,
                { 80.0f, 250.0f, 1000.0f, 3500.0f, 8000.0f },
                { 0.0f, -1.5f, 0.5f, 1.5f, 1.0f },
                { 0.707f, 0.707f, 1.0f, 1.0f, 0.707f },
                { -20.0f, -18.0f, -16.0f }, { 2.0f, 2.0f, 2.5f }, { 20.0f, 12.0f, 6.0f }, { 150.0f, 100.0f, 70.0f }, { 2.0f, 2.0f, 1.5f },
                -22.0f, 0.45f, -48.0f, -20.0f, 0.25f, -32.0f, -10.0f, 1.5f, 0.10f, 1.10f, -2.0f
            },
            // TV Broadcast Preset
            {
                "TV Broadcast", true, ProcessingMode::Auto,
                { 80.0f, 240.0f, 1100.0f, 3000.0f, 8000.0f },
                { 0.0f, -1.0f, 0.8f, 1.2f, 1.0f },
                { 0.707f, 0.707f, 1.0f, 1.0f, 0.707f },
                { -18.0f, -16.0f, -14.0f }, { 1.8f, 2.0f, 2.2f }, { 30.0f, 20.0f, 10.0f }, { 250.0f, 150.0f, 100.0f }, { 1.5f, 2.0f, 1.5f },
                -20.0f, 0.5f, -50.0f, -24.0f, 0.30f, -30.0f, -8.0f, 1.0f, 0.08f, 1.05f, -2.0f
            },
            // Sports Commentary
            {
                "Sports Commentary", true, ProcessingMode::Speech,
                { 90.0f, 250.0f, 1000.0f, 2500.0f, 7000.0f },
                { 0.0f, -4.0f, 2.0f, 3.0f, 1.0f },
                { 0.707f, 0.707f, 1.0f, 1.0f, 0.707f },
                { -22.0f, -22.0f, -20.0f }, { 3.0f, 3.0f, 3.0f }, { 15.0f, 8.0f, 4.0f }, { 120.0f, 90.0f, 50.0f }, { 4.0f, 4.0f, 3.0f },
                -26.0f, 0.75f, -42.0f, -24.0f, 0.55f, -28.0f, -18.0f, 1.0f, 0.05f, 1.0f, -2.0f
            },
            // Worship Music
            {
                "Worship Music", true, ProcessingMode::Music,
                { 25.0f, 250.0f, 1000.0f, 3500.0f, 8000.0f },
                { 1.0f, -1.0f, 0.5f, 1.5f, 1.2f },
                { 0.707f, 0.707f, 1.0f, 1.0f, 0.707f },
                { -20.0f, -16.0f, -14.0f }, { 1.8f, 2.0f, 2.5f }, { 30.0f, 20.0f, 10.0f }, { 250.0f, 180.0f, 120.0f }, { 1.5f, 2.0f, 1.5f },
                -20.0f, 0.3f, -50.0f, -20.0f, 0.15f, -32.0f, -10.0f, 2.0f, 0.20f, 1.25f, -2.0f
            },
            // Corporate Livestream
            {
                "Corporate Livestream", true, ProcessingMode::Auto,
                { 80.0f, 250.0f, 1000.0f, 3500.0f, 8000.0f },
                { 0.0f, -2.0f, 1.0f, 1.5f, 1.0f },
                { 0.707f, 0.707f, 1.0f, 1.0f, 0.707f },
                { -18.0f, -18.0f, -16.0f }, { 2.0f, 2.2f, 2.5f }, { 20.0f, 12.0f, 6.0f }, { 180.0f, 120.0f, 80.0f }, { 2.0f, 2.0f, 1.5f },
                -22.0f, 0.5f, -46.0f, -24.0f, 0.40f, -32.0f, -12.0f, 1.0f, 0.05f, 1.05f, -2.0f
            },
            // Conference Speech
            {
                "Conference Speech", true, ProcessingMode::Speech,
                { 90.0f, 250.0f, 1000.0f, 3000.0f, 8000.0f },
                { 0.0f, -3.0f, 2.0f, 2.0f, 1.5f },
                { 0.707f, 0.707f, 1.0f, 1.0f, 0.707f },
                { -18.0f, -18.0f, -18.0f }, { 2.2f, 2.2f, 2.2f }, { 25.0f, 15.0f, 8.0f }, { 180.0f, 120.0f, 75.0f }, { 3.0f, 3.0f, 2.0f },
                -22.0f, 0.6f, -44.0f, -24.0f, 0.50f, -30.0f, -14.0f, 1.0f, 0.05f, 1.0f, -2.0f
            },
            // Hybrid Worship/Music
            {
                "Hybrid Worship", true, ProcessingMode::Auto,
                { 50.0f, 250.0f, 1000.0f, 3500.0f, 8000.0f },
                { 0.5f, -2.0f, 1.0f, 2.0f, 1.5f },
                { 0.707f, 0.707f, 1.0f, 1.0f, 0.707f },
                { -22.0f, -18.0f, -16.0f }, { 2.0f, 2.5f, 2.8f }, { 25.0f, 15.0f, 8.0f }, { 220.0f, 140.0f, 90.0f }, { 2.0f, 3.0f, 2.0f },
                -22.0f, 0.45f, -46.0f, -24.0f, 0.35f, -32.0f, -12.0f, 1.8f, 0.18f, 1.20f, -2.0f
            }
        };
    }

    static void LoadPresetToParams(const Preset& preset, ProcessingParameters& params) {
        params.mode.store(static_cast<int32_t>(preset.mode), std::memory_order_relaxed);
        
        for (int i = 0; i < 5; ++i) {
            params.eqFreq[i].store(preset.eqFreq[i], std::memory_order_relaxed);
            params.eqGain[i].store(preset.eqGain[i], std::memory_order_relaxed);
            params.eqQ[i].store(preset.eqQ[i], std::memory_order_relaxed);
        }

        for (int i = 0; i < 3; ++i) {
            params.compThreshold[i].store(preset.compThreshold[i], std::memory_order_relaxed);
            params.compRatio[i].store(preset.compRatio[i], std::memory_order_relaxed);
            params.compAttack[i].store(preset.compAttack[i], std::memory_order_relaxed);
            params.compRelease[i].store(preset.compRelease[i], std::memory_order_relaxed);
            params.compMakeup[i].store(preset.compMakeup[i], std::memory_order_relaxed);
        }

        params.deesserThreshold.store(preset.deesserThreshold, std::memory_order_relaxed);
        params.deesserAmount.store(preset.deesserAmount, std::memory_order_relaxed);

        params.gateThreshold.store(preset.gateThreshold, std::memory_order_relaxed);
        params.gateDepth.store(preset.gateDepth, std::memory_order_relaxed);

        params.nrAmount.store(preset.nrAmount, std::memory_order_relaxed);

        params.duckThreshold.store(preset.duckThreshold, std::memory_order_relaxed);
        params.duckDepth.store(preset.duckDepth, std::memory_order_relaxed);

        params.satDrive.store(preset.satDrive, std::memory_order_relaxed);
        params.satMix.store(preset.satMix, std::memory_order_relaxed);

        params.stereoWidth.store(preset.stereoWidth, std::memory_order_relaxed);
        params.limitCeiling.store(preset.limitCeiling, std::memory_order_relaxed);
    }

    static std::string Serialize(const std::string& presetName, const ProcessingParameters& params) {
        std::stringstream ss;
        ss << "{\n";
        ss << "  \"name\": \"" << presetName << "\",\n";
        ss << "  \"mode\": " << params.mode.load() << ",\n";
        
        ss << "  \"eqFreq\": [" << params.eqFreq[0].load() << ", " << params.eqFreq[1].load() << ", " 
           << params.eqFreq[2].load() << ", " << params.eqFreq[3].load() << ", " << params.eqFreq[4].load() << "],\n";
        ss << "  \"eqGain\": [" << params.eqGain[0].load() << ", " << params.eqGain[1].load() << ", " 
           << params.eqGain[2].load() << ", " << params.eqGain[3].load() << ", " << params.eqGain[4].load() << "],\n";
        ss << "  \"eqQ\": [" << params.eqQ[0].load() << ", " << params.eqQ[1].load() << ", " 
           << params.eqQ[2].load() << ", " << params.eqQ[3].load() << ", " << params.eqQ[4].load() << "],\n";
        
        ss << "  \"compThreshold\": [" << params.compThreshold[0].load() << ", " << params.compThreshold[1].load() << ", " << params.compThreshold[2].load() << "],\n";
        ss << "  \"compRatio\": [" << params.compRatio[0].load() << ", " << params.compRatio[1].load() << ", " << params.compRatio[2].load() << "],\n";
        ss << "  \"compAttack\": [" << params.compAttack[0].load() << ", " << params.compAttack[1].load() << ", " << params.compAttack[2].load() << "],\n";
        ss << "  \"compRelease\": [" << params.compRelease[0].load() << ", " << params.compRelease[1].load() << ", " << params.compRelease[2].load() << "],\n";
        ss << "  \"compMakeup\": [" << params.compMakeup[0].load() << ", " << params.compMakeup[1].load() << ", " << params.compMakeup[2].load() << "],\n";
        
        ss << "  \"deesserThreshold\": " << params.deesserThreshold.load() << ",\n";
        ss << "  \"deesserAmount\": " << params.deesserAmount.load() << ",\n";
        ss << "  \"gateThreshold\": " << params.gateThreshold.load() << ",\n";
        ss << "  \"gateDepth\": " << params.gateDepth.load() << ",\n";
        ss << "  \"nrAmount\": " << params.nrAmount.load() << ",\n";
        ss << "  \"duckThreshold\": " << params.duckThreshold.load() << ",\n";
        ss << "  \"duckDepth\": " << params.duckDepth.load() << ",\n";
        ss << "  \"satDrive\": " << params.satDrive.load() << ",\n";
        ss << "  \"satMix\": " << params.satMix.load() << ",\n";
        ss << "  \"stereoWidth\": " << params.stereoWidth.load() << ",\n";
        ss << "  \"limitCeiling\": " << params.limitCeiling.load() << "\n";
        ss << "}";
        return ss.str();
    }

    static bool Deserialize(const std::string& json, ProcessingParameters& params, std::string& outPresetName) {
        try {
            // A simple, bulletproof, dependency-free JSON parser for our custom preset schema
            auto extractFloat = [&](const std::string& key) -> float {
                size_t pos = json.find("\"" + key + "\"");
                if (pos == std::string::npos) return 0.0f;
                pos = json.find(":", pos);
                if (pos == std::string::npos) return 0.0f;
                return std::stof(json.substr(pos + 1));
            };

            auto extractInt = [&](const std::string& key) -> int {
                size_t pos = json.find("\"" + key + "\"");
                if (pos == std::string::npos) return 0;
                pos = json.find(":", pos);
                if (pos == std::string::npos) return 0;
                return std::stoi(json.substr(pos + 1));
            };

            auto extractFloatArray = [&](const std::string& key, float* dest, int maxLen) {
                size_t pos = json.find("\"" + key + "\"");
                if (pos == std::string::npos) return;
                pos = json.find("[", pos);
                if (pos == std::string::npos) return;
                size_t endPos = json.find("]", pos);
                if (endPos == std::string::npos) return;
                
                std::string arrayStr = json.substr(pos + 1, endPos - pos - 1);
                std::stringstream ss(arrayStr);
                std::string item;
                int idx = 0;
                while (std::getline(ss, item, ',') && idx < maxLen) {
                    dest[idx++] = std::stof(item);
                }
            };

            // Extract preset name
            size_t namePos = json.find("\"name\"");
            if (namePos != std::string::npos) {
                namePos = json.find(":", namePos);
                size_t startQuote = json.find("\"", namePos);
                size_t endQuote = json.find("\"", startQuote + 1);
                if (startQuote != std::string::npos && endQuote != std::string::npos) {
                    outPresetName = json.substr(startQuote + 1, endQuote - startQuote - 1);
                }
            }

            params.mode.store(extractInt("mode"), std::memory_order_relaxed);

            float tempFreq[5]{};
            float tempGain[5]{};
            float tempQ[5]{};
            extractFloatArray("eqFreq", tempFreq, 5);
            extractFloatArray("eqGain", tempGain, 5);
            extractFloatArray("eqQ", tempQ, 5);
            for (int i = 0; i < 5; ++i) {
                params.eqFreq[i].store(tempFreq[i], std::memory_order_relaxed);
                params.eqGain[i].store(tempGain[i], std::memory_order_relaxed);
                params.eqQ[i].store(tempQ[i], std::memory_order_relaxed);
            }

            float tempThresh[3]{};
            float tempRatio[3]{};
            float tempAtt[3]{};
            float tempRel[3]{};
            float tempMake[3]{};
            extractFloatArray("compThreshold", tempThresh, 3);
            extractFloatArray("compRatio", tempRatio, 3);
            extractFloatArray("compAttack", tempAtt, 3);
            extractFloatArray("compRelease", tempRel, 3);
            extractFloatArray("compMakeup", tempMake, 3);
            for (int i = 0; i < 3; ++i) {
                params.compThreshold[i].store(tempThresh[i], std::memory_order_relaxed);
                params.compRatio[i].store(tempRatio[i], std::memory_order_relaxed);
                params.compAttack[i].store(tempAtt[i], std::memory_order_relaxed);
                params.compRelease[i].store(tempRel[i], std::memory_order_relaxed);
                params.compMakeup[i].store(tempMake[i], std::memory_order_relaxed);
            }

            params.deesserThreshold.store(extractFloat("deesserThreshold"), std::memory_order_relaxed);
            params.deesserAmount.store(extractFloat("deesserAmount"), std::memory_order_relaxed);
            params.gateThreshold.store(extractFloat("gateThreshold"), std::memory_order_relaxed);
            params.gateDepth.store(extractFloat("gateDepth"), std::memory_order_relaxed);
            params.nrAmount.store(extractFloat("nrAmount"), std::memory_order_relaxed);
            params.duckThreshold.store(extractFloat("duckThreshold"), std::memory_order_relaxed);
            params.duckDepth.store(extractFloat("duckDepth"), std::memory_order_relaxed);
            params.satDrive.store(extractFloat("satDrive"), std::memory_order_relaxed);
            params.satMix.store(extractFloat("satMix"), std::memory_order_relaxed);
            params.stereoWidth.store(extractFloat("stereoWidth"), std::memory_order_relaxed);
            params.limitCeiling.store(extractFloat("limitCeiling"), std::memory_order_relaxed);

            return true;
        } catch (...) {
            return false;
        }
    }

    static bool SaveUserPreset(const std::string& path, const std::string& presetName, const ProcessingParameters& params) {
        std::ofstream file(path);
        if (!file.is_open()) return false;
        file << Serialize(presetName, params);
        file.close();
        return true;
    }

    static bool LoadUserPreset(const std::string& path, ProcessingParameters& params, std::string& outPresetName) {
        std::ifstream file(path);
        if (!file.is_open()) return false;
        std::stringstream ss;
        ss << file.rdbuf();
        file.close();
        return Deserialize(ss.str(), params, outPresetName);
    }
};

} // namespace LoudLock
