// Apply ion gates to an online run while it goes on, without touching it.
//
//   root -l 'live_ion_gates.C("/path/to/live_ions", "my_gates")'
//
// ions: the folder given to IonCorrelations::SaveLiveIonTable in the online run.
// gates: a folder with FrsGate files. Files that are added, changed or removed are noticed within seconds.
//   Every gate is applied to all the ions in the folder, also those from before the gate was made.
// port: the spectra are shown in the browser at this port of this computer. 0 switches that off.
// minutes: only use ions saved from this many minutes before the start. 0 uses them all.
//
// Draw a new gate at the same time in another terminal. Start draw_frs_gate.C in the gates folder:
//   root -l '/path/to/c4Root/macros/util/draw_frs_gate.C("/path/to/live_ions/ions_*.root")'
//
// Stop with Ctrl-C. The online run does not notice. See documentation/ION_CORRELATIONS.md.

#include "gate_ion_table.C"

#include <ctime>
#include <map>

class LiveIonGates
{
public:
    LiveIonGates(const TString& ions, const TString& gates, double minutes = 0) : fIons(ions), fGates(gates)
    {
        // Otherwise the web page lists the folder a second time, as part of ROOT itself.
        if (auto* mother = fOutput->GetMotherDir()) mother->GetList()->Remove(fOutput);
        // The file names hold the time of saving in UTC, and sort by it.
        if (minutes > 0)
        {
            const std::time_t start = std::time(nullptr) - static_cast<std::time_t>(60 * minutes);
            char text[32];
            std::strftime(text, sizeof(text), "ions_%Y%m%d-%H%M%S", std::gmtime(&start));
            fOldest = text;
        }
    }

    TDirectory* Spectra() const { return fOutput; }
    const GateHistograms* Get(const TString& gate) const
    {
        const auto found = fEntries.find(gate + ".root");
        return found == fEntries.end() ? nullptr : found->second.histograms.get();
    }
    std::size_t Tables() const { return fTables.size(); }

    // Look for new gates and new ions. Returns whether the spectra changed.
    bool Update(const std::function<bool()>& idle = {})
    {
        bool changed = FindTables();
        changed = FindGates() || changed;

        // Gates that still need the same tables are filled together. Usually that is all of them.
        std::map<std::vector<TString>, std::vector<Entry*>> work;
        for (auto& [file, entry] : fEntries)
        {
            if (!entry.histograms) continue;
            std::vector<TString> missing;
            for (const auto& table : fTables)
                if (!entry.read.count(table)) missing.push_back(table);
            if (!missing.empty()) work[missing].push_back(&entry);
        }
        for (const auto& [tables, entries] : work)
        {
            TChain chain("Ions");
            for (const auto& table : tables) chain.Add(fIons + "/" + table);
            std::vector<GateHistograms*> outputs;
            for (auto* entry : entries) outputs.push_back(entry->histograms.get());
            const bool done = FillIonGates(chain, outputs, fDetectors, fBetweenSpills, idle) >= 0;
            for (auto* entry : entries)
            {
                // Half a table may have been counted, for example because the online run deleted it just now.
                // Start this gate again at the next update.
                if (!done) Clear(*entry);
                else
                {
                    entry->read.insert(tables.begin(), tables.end());
                    if (fBetweenSpills) entry->histograms->DivideByOpenImplants();
                }
            }
            changed = true;
        }
        return changed;
    }

    void Print() const
    {
        std::cout << TDatime().AsSQLString() << "  " << fTables.size() << " tables";
        for (const auto& [file, entry] : fEntries)
            if (entry.histograms) std::cout << "  " << entry.histograms->gate->GetName() << ": " << entry.histograms->ions << " ions";
        std::cout << std::endl;
    }

private:
    struct Entry
    {
        Long64_t size = -1;
        Long_t modified = 0;
        std::unique_ptr<GateHistograms> histograms; // Null if the file is not a usable gate
        std::set<TString> read;
    };

    // All the tables of one run have the same settings.
    struct Settings
    {
        double window = 0;
        bool betweenSpills = false;
        std::vector<std::string> detectors;
        bool operator==(const Settings& other) const
        {
            return window == other.window && betweenSpills == other.betweenSpills && detectors == other.detectors;
        }
    };

    TString fIons, fGates, fOldest;
    TDirectory* fOutput = new TDirectory("LiveIons", "Gates on the ions of the online run", "", 0);
    std::map<TString, Entry> fEntries; // By file name
    std::set<TString> fTables;
    std::map<TString, Settings> fRuns;
    std::set<TString> fSkippedRuns;
    bool fWarnedOverlap = false;
    double fWindow = 0;
    bool fBetweenSpills = false;
    std::vector<std::string> fDetectors;

    static std::set<TString> List(const TString& folder, const TString& start)
    {
        std::set<TString> files;
        void* directory = gSystem->OpenDirectory(folder);
        if (!directory) return files;
        while (const char* entry = gSystem->GetDirEntry(directory))
        {
            const TString name = entry;
            if (name.BeginsWith(start) && name.EndsWith(".root") && !name.BeginsWith(".")) files.insert(name);
        }
        gSystem->FreeDirectory(directory);
        return files;
    }

    // ions_<time saved>_<run>_<number>.root
    static TString RunOf(const TString& table)
    {
        const auto first = table.Index("_", 5), last = table.Last('_');
        return first < 0 || last <= first ? TString() : TString(table(first + 1, last - first - 1));
    }

    // Starts a gate with empty histograms.
    void Clear(Entry& entry)
    {
        auto gate = std::move(entry.histograms->gate);
        RemoveFolder(gate->GetName().c_str());
        entry.histograms = std::make_unique<GateHistograms>();
        entry.histograms->gate = std::move(gate);
        entry.read.clear();
        TDirectory::TContext context;
        entry.histograms->Book(fOutput, fWindow, fDetectors, fBetweenSpills);
    }

    void RemoveFolder(const TString& name)
    {
        auto* folder = fOutput->GetList()->FindObject(name);
        if (!folder) return;
        fOutput->GetList()->Remove(folder);
        delete folder;
    }

    bool FindTables()
    {
        auto found = List(fIons, "ions_");
        found.erase(found.begin(), found.lower_bound(fOldest));
        if (found.empty())
        {
            const bool changed = !fTables.empty();
            fTables.clear();
            return changed;
        }
        // Tables with different windows or detectors cannot be added up. The latest run decides.
        for (const auto& table : found)
        {
            const auto run = RunOf(table);
            if (fRuns.count(run)) continue;
            TDirectory::TContext context;
            std::unique_ptr<TFile> file(TFile::Open(fIons + "/" + table));
            auto* ions = file && !file->IsZombie() ? file->Get<TTree>("Ions") : nullptr;
            if (ions) fRuns[run] = {ions->GetMaximum("window"), ions->GetBranch("open_from") != nullptr, GammaDetectors(*ions)};
        }
        const auto latest = fRuns.find(RunOf(*found.rbegin()));
        if (latest == fRuns.end()) return false;
        const auto& settings = latest->second;
        if (!(settings == Settings{fWindow, fBetweenSpills, fDetectors}))
        {
            fWindow = settings.window;
            fBetweenSpills = settings.betweenSpills;
            fDetectors = settings.detectors;
            for (auto& [file, entry] : fEntries)
                if (entry.histograms) Clear(entry);
        }

        std::set<TString> tables, finishedRuns;
        TString previous;
        for (const auto& table : found)
        {
            const auto run = RunOf(table);
            if (run != previous)
            {
                finishedRuns.insert(previous);
                if (finishedRuns.count(run) && !fWarnedOverlap)
                {
                    fWarnedOverlap = true;
                    std::cerr << "WARNING: two tasks or runs save ions in " << fIons << " at the same time. "
                              << "Ions can count twice. Give each its own folder\n";
                }
                previous = run;
            }
            const auto known = fRuns.find(run);
            if (known == fRuns.end()) continue;
            if (known->second == settings) tables.insert(table);
            else if (fSkippedRuns.insert(run).second)
                std::cerr << "Leaving out the run " << run
                          << ": its implant-beta window or detectors differ from those of the latest run\n";
        }
        const bool changed = tables != fTables;
        fTables = std::move(tables);
        return changed;
    }

    bool FindGates()
    {
        if (fWindow <= 0) return false; // No ions yet
        bool changed = false;
        const auto files = List(fGates, "");
        for (auto entry = fEntries.begin(); entry != fEntries.end();)
        {
            if (files.count(entry->first))
            {
                ++entry;
                continue;
            }
            if (entry->second.histograms) RemoveFolder(entry->second.histograms->gate->GetName().c_str());
            entry = fEntries.erase(entry);
            changed = true;
        }
        for (const auto& file : files)
        {
            const TString path = fGates + "/" + file;
            FileStat_t status;
            if (gSystem->GetPathInfo(path, status) != 0) continue;
            auto& entry = fEntries[file];
            if (entry.size == status.fSize && entry.modified == status.fMtime) continue;
            // Another program may still be writing it.
            if (std::time(nullptr) - status.fMtime < 2 && std::time(nullptr) >= status.fMtime) continue;
            entry.size = status.fSize;
            entry.modified = status.fMtime;
            auto gate = OpenIonGate(path);
            if (!gate)
            {
                if (entry.histograms) RemoveFolder(entry.histograms->gate->GetName().c_str());
                entry.histograms.reset();
                continue;
            }
            if (!entry.histograms) entry.histograms = std::make_unique<GateHistograms>();
            entry.histograms->gate = std::move(gate);
            Clear(entry);
            changed = true;
        }
        return changed;
    }
};

void live_ion_gates(const char* ions, const char* gates, int port = 6970, double minutes = 0)
{
    for (const char* folder : {ions, gates})
    {
        FileStat_t status;
        if (gSystem->GetPathInfo(folder, status) == 0 && R_ISDIR(status.fMode)) continue;
        std::cerr << folder << " is not a folder\n";
        return;
    }
    FairLogger::GetLogger()->SetLogScreenLevel("warn"); // Not the long line of FrsGate for each gate
    LiveIonGates live(ions, gates, minutes);
    std::unique_ptr<THttpServer> server;
    if (port > 0)
    {
        server = std::make_unique<THttpServer>(Form("http:%d", port));
        if (!server->IsAnyEngine())
        {
            std::cerr << "Port " << port << " cannot be used. Give another one as third argument\n";
            return;
        }
        server->SetReadOnly(kTRUE);
        server->Register("/", live.Spectra());
        server->SetItemField("/", "_monitoring", "5000"); // Refresh the open spectra every 5 s
        std::cout << "Spectra: http://" << gSystem->HostName() << ":" << port << "\n";
    }
    std::cout << "Ions from " << ions << ", gates from " << gates << ". Stop with Ctrl-C\n";

    bool running = true;
    const auto idle = [&running] { return running = running && !gSystem->ProcessEvents(); };
    std::time_t lastTable = std::time(nullptr);
    std::size_t tables = 0;
    bool waiting = false;
    while (idle())
    {
        if (live.Update(idle) && running) live.Print();
        if (live.Tables() == 0 && !waiting)
        {
            waiting = true;
            std::cout << "Waiting for the first ions" << std::endl;
        }
        if (live.Tables() != tables)
        {
            tables = live.Tables();
            lastTable = std::time(nullptr);
        }
        else if (std::time(nullptr) - lastTable > 300)
        {
            std::cout << "No new ions for 5 minutes. Is the beam on, and the online run saving to " << ions << "?" << std::endl;
            lastTable = std::time(nullptr);
        }
        for (int i = 0; i < 40 && idle(); ++i) gSystem->Sleep(50);
    }
}
