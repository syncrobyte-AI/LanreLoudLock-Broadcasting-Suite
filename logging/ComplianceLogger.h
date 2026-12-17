#pragma once
#include "../core/Types.h"
#include "../core/LockFreeQueue.h"
#include <string>
#include <fstream>
#include <thread>
#include <atomic>
#include <chrono>
#include <sstream>
#include <iostream>

namespace LoudLock {

struct ComplianceLogEntry {
    double timeSeconds;
    float momentaryLufs;
    float shortTermLufs;
    float integratedLufs;
    float loudnessRange;
    float truePeakL;
    float truePeakR;
    float limiterGr;
    bool outOfCompliance;
};

class ComplianceLogger {
public:
    ComplianceLogger() : running(false), csvPath(""), jsonPath("") {}

    ~ComplianceLogger() {
        Stop();
    }

    // Start logging threads
    bool Start(const std::string& directoryPath, const std::string& sessionName) {
        if (running) return true;

        csvPath = directoryPath + "/" + sessionName + "_compliance_report.csv";
        jsonPath = directoryPath + "/" + sessionName + "_compliance_report.json";

        // Create CSV header
        std::ofstream csvFile(csvPath);
        if (csvFile.is_open()) {
            csvFile << "Timestamp(s),MomentaryLUFS,ShortTermLUFS,IntegratedLUFS,LRA,TruePeakLeft(dBTP),TruePeakRight(dBTP),LimiterGR(dB),Compliant\n";
            csvFile.close();
        } else {
            return false;
        }

        // Initialize JSON file
        std::ofstream jsonFile(jsonPath);
        if (jsonFile.is_open()) {
            jsonFile << "[\n";
            jsonFile.close();
        } else {
            return false;
        }

        running = true;
        firstJsonEntry = true;
        
        // Spawn background worker thread
        workerThread = std::thread(&ComplianceLogger::WriteThreadLoop, this);
        return true;
    }

    // Stop logging threads and finalize files
    void Stop() {
        if (!running) return;

        running = false;
        if (workerThread.joinable()) {
            workerThread.join();
        }

        // Close JSON array
        std::ofstream jsonFile(jsonPath, std::ios::app);
        if (jsonFile.is_open()) {
            jsonFile << "\n]\n";
            jsonFile.close();
        }
    }

    // Push log entry from audio thread (real-time safe)
    bool LogEntry(float m, float st, float intg, float lra, float tpL, float tpR, float gr, bool isOutOfCompliance) {
        auto now = std::chrono::steady_clock::now();
        if (firstLog) {
            sessionStart = now;
            firstLog = false;
        }
        
        std::chrono::duration<double> elapsed = now - sessionStart;

        ComplianceLogEntry entry;
        entry.timeSeconds = elapsed.count();
        entry.momentaryLufs = m;
        entry.shortTermLufs = st;
        entry.integratedLufs = intg;
        entry.loudnessRange = lra;
        entry.truePeakL = tpL;
        entry.truePeakR = tpR;
        entry.limiterGr = gr;
        entry.outOfCompliance = isOutOfCompliance;

        return logQueue.Push(entry);
    }

private:
    std::string csvPath;
    std::string jsonPath;
    
    LockFreeQueue<ComplianceLogEntry, 2048> logQueue;
    
    std::thread workerThread;
    std::atomic<bool> running;
    
    bool firstJsonEntry = true;
    bool firstLog = true;
    std::chrono::steady_clock::time_point sessionStart;

    // Background thread loop to perform non-blocking file writes
    void WriteThreadLoop() {
        while (running || !logQueue.IsEmpty()) {
            ComplianceLogEntry entry;
            
            if (logQueue.Pop(entry)) {
                // Write CSV
                std::ofstream csvFile(csvPath, std::ios::app);
                if (csvFile.is_open()) {
                    csvFile << entry.timeSeconds << ","
                            << entry.momentaryLufs << ","
                            << entry.shortTermLufs << ","
                            << entry.integratedLufs << ","
                            << entry.loudnessRange << ","
                            << entry.truePeakL << ","
                            << entry.truePeakR << ","
                            << entry.limiterGr << ","
                            << (entry.outOfCompliance ? "FALSE" : "TRUE") << "\n";
                    csvFile.close();
                }

                // Write JSON
                std::ofstream jsonFile(jsonPath, std::ios::app);
                if (jsonFile.is_open()) {
                    if (!firstJsonEntry) {
                        jsonFile << ",\n";
                    }
                    firstJsonEntry = false;

                    jsonFile << "  {\n"
                             << "    \"timestamp\": " << entry.timeSeconds << ",\n"
                             << "    \"momentaryLUFS\": " << entry.momentaryLufs << ",\n"
                             << "    \"shortTermLUFS\": " << entry.shortTermLufs << ",\n"
                             << "    \"integratedLUFS\": " << entry.integratedLufs << ",\n"
                             << "    \"loudnessRange\": " << entry.loudnessRange << ",\n"
                             << "    \"truePeakLeft\": " << entry.truePeakL << ",\n"
                             << "    \"truePeakRight\": " << entry.truePeakR << ",\n"
                             << "    \"limiterGR\": " << entry.limiterGr << ",\n"
                             << "    \"compliant\": " << (entry.outOfCompliance ? "false" : "true") << "\n"
                             << "  }";
                    jsonFile.close();
                }
            } else {
                // Sleep briefly to avoid CPU thrashing
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
        }
    }
};

} // namespace LoudLock
