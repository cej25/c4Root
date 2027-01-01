#ifndef LIVE_ION_TABLE_H
#define LIVE_ION_TABLE_H

#include "Rtypes.h"

#include <chrono>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

class IonTable;
struct IonRow;

// Saves the ions of an online run while it runs, as a series of small ion tables in one folder.
//
// The run must never wait for this. A table is made in memory, and a thread of its own writes it
// to disk. If the disk is full or too slow, tables are left out and counted, and the run goes on.
// A file gets its final name when it is complete, so other programs can read the folder at any time.
class LiveIonTable
{
public:
    struct Settings
    {
        std::string folder;
        std::size_t maximumBytes = 0;           // For the whole folder. The oldest tables are deleted.
        std::chrono::nanoseconds interval{0};   // Time between two tables
        Double_t window = 0;                    // Implant-beta window [s]
        std::vector<std::string> gammaDetectors;
        bool betweenSpills = false;
    };

    // Null if the folder cannot be used. problem then says why.
    static std::unique_ptr<LiveIonTable> Create(const Settings& settings, std::string& problem);
    ~LiveIonTable();

    void Fill(IonRow& row); // Takes the contents of row
    // Hands the table over for writing if it is time. Returns a new problem to report, or nothing.
    std::string Update();
    void Close(); // Waits a few seconds at most
    std::string Summary() const;

private:
    struct Writer;

    LiveIonTable() = default;
    bool StartTable();
    void HandOver();

    Settings fSettings;
    std::string fRun; // Part of the file names, different for each run and task
    std::unique_ptr<IonTable> fTable;
    std::shared_ptr<Writer> fWriter; // Shared with the thread
    std::chrono::steady_clock::time_point fStart;
    unsigned fNumber = 0;
    ULong64_t fReported = 0;
    std::chrono::steady_clock::time_point fLastReport;
};

#endif
