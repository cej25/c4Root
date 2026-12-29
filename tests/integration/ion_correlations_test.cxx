// Build the ion_correlations_test target and run it in the configured c4Root environment.
#undef NDEBUG
#include <cassert>

#include "AidaHitData.h"
#include "BB7FebexHitData.h"
#include "DegasCalData.h"
#include "FairRootFileSink.h"
#include "FairRootManager.h"
#include "FairRunAna.h"
#include "FrsHitData.h"
#include "EventHeader.h"
#include "FrsGate.h"
#include "IonCorrelationsNearline.h"
#include "TAidaConfiguration.h"
#include "TCorrelationsConfiguration.h"
#include "TDegasConfiguration.h"

#include "TClonesArray.h"
#include "TCutG.h"
#include "TFile.h"
#include "TH2.h"
#include "TROOT.h"
#include "TString.h"
#include "TSystem.h"
#include "TTree.h"
#include "TF1.h"
#include "TH1.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace
{
constexpr double second = 1e9; // Target times are in ns

struct Input
{
    std::vector<AidaHit>* implants = new std::vector<AidaHit>;
    std::vector<AidaHit>* betas = new std::vector<AidaHit>;
    std::vector<BB7FebexHitItem>* bb7Implants = new std::vector<BB7FebexHitItem>;
    std::vector<BB7FebexHitItem>* bb7Betas = new std::vector<BB7FebexHitItem>;
    std::vector<FrsHitItem>* frs = new std::vector<FrsHitItem>;
    TClonesArray* degas = nullptr;

    void Clear()
    {
        implants->clear();
        betas->clear();
        bb7Implants->clear();
        bb7Betas->clear();
        frs->clear();
        degas->Clear("C");
    }
} input;

template<class Hit>
void Add(std::vector<Hit>* hits, double seconds, int strip, double energy)
{
    auto& hit = hits->emplace_back();
    hit.Time = static_cast<Long64_t>(seconds * second);
    hit.DSSD = 1;
    hit.StripXMin = hit.StripXMax = hit.StripYMin = hit.StripYMax = strip;
    hit.StripX = hit.StripY = strip;
    hit.Energy = energy;
    hit.Stopped = true;
}

void AddGamma(double energy)
{
    auto* hit = static_cast<DegasCalData*>(input.degas->ConstructedAt(input.degas->GetEntriesFast()));
    hit->Set_channel_energy(energy);
    hit->Set_detector_id(1);
    hit->Set_crystal_id(0);
}

struct Analysis
{
    std::string name;
    std::unique_ptr<IonCorrelationsNearline> task;

    Analysis(const std::string& taskName, bool useDegas) : name(taskName), task(new IonCorrelationsNearline(taskName.c_str()))
    {
        task->RequireFrs(false);
        task->CorrelateTargetStack("AIDA");
        task->CorrelateImplantBetas(std::chrono::milliseconds{600});
        task->SubtractRandomBackground();
        if (useDegas) task->CorrelateGammas("DEGAS");
    }

    TH1* Get(const std::string& histogram, const std::string& gate = "NoFRS") const
    {
        auto* result = FairRootManager::Instance()->GetOutFile()->Get<TH1>((name + "_" + gate + "/" + histogram).c_str());
        assert(result);
        return result;
    }
    TH1* Background(const std::string& histogram, const std::string& gate = "NoFRS") const
    {
        return Get("RandomBackground/" + histogram, gate);
    }

    void Event()
    {
        task->Exec("");
        input.Clear();
    }
    void Implant(double seconds, int strip = 10)
    {
        Add(input.implants, seconds, strip, 5000);
        Event();
    }
    void Beta(double seconds, int strip = 10, double gamma = 0)
    {
        Add(input.betas, seconds, strip, 500);
        if (gamma > 0) AddGamma(gamma);
        Event();
    }
};

void TestPairs()
{
    Analysis analysis("Pairs", true);
    assert(analysis.task->Init() == kSUCCESS);

    analysis.Beta(99.5, 10, 700);      // 0.5 s before A, too early for B
    analysis.Implant(100.0);           // A
    analysis.Beta(100.1, 10, 300);     // 0.1 s after A, 0.2 s before B
    analysis.Beta(100.2, 20, 900);     // Another position
    analysis.Implant(100.3);           // B
    analysis.Beta(100.5, 10, 300);     // 0.5 s after A, 0.2 s after B
    analysis.Beta(101.5, 10, 900);     // Outside every window

    // The original rule takes only the latest implant.
    assert(analysis.Get("implant_beta_dt")->GetEntries() == 2);

    const auto* time = analysis.Background("implant_beta_dt_signed");
    assert(time->GetEntries() == 5);
    assert(time->Integral(1, 500) == 2);
    assert(time->Integral(501, 1000) == 3);
    assert(analysis.Background("implant_beta_dt_subtracted")->GetSumOfWeights() == 1);
    assert(analysis.Background("beta_energy_after")->GetEntries() == 3);
    assert(analysis.Background("beta_energy_before")->GetEntries() == 2);

    const auto* gamma = analysis.Background("DEGAS_energy_subtracted");
    assert(gamma->GetBinContent(gamma->FindFixBin(300)) == 2);
    assert(gamma->GetBinContent(gamma->FindFixBin(700)) == -1);
    assert(gamma->GetBinContent(gamma->FindFixBin(900)) == 0);
    assert(std::abs(gamma->GetBinError(gamma->FindFixBin(300)) - 2) < 1e-9); // 3 after and 1 before

    // One event holding an earlier beta, an implant and two hits of a later beta.
    Add(input.betas, 200.0, 10, 500);
    Add(input.implants, 200.1, 10, 5000);
    Add(input.betas, 200.2, 10, 500);
    Add(input.betas, 200.2, 10, 500);
    AddGamma(1200);
    analysis.Event();
    assert(time->GetEntries() == 8);
    const auto* after = analysis.Background("DEGAS_energy_after");
    const auto* before = analysis.Background("DEGAS_energy_before");
    assert(after->GetBinContent(after->FindFixBin(1200)) == 1);
    assert(before->GetBinContent(before->FindFixBin(1200)) == 1);
}

// Only implants with an ion in the FRS belong to the AnyFRS group.
void TestIonSelection()
{
    IonCorrelationsNearline task("Selection");
    task.CorrelateTargetStack("BB7");
    task.CorrelateImplantBetas(std::chrono::milliseconds{600});
    task.SubtractRandomBackground();
    assert(task.Init() == kSUCCESS);
    const auto event = [&task] {
        task.Exec("");
        input.Clear();
    };
    Add(input.bb7Betas, 99.9, 10, 500);
    event();
    Add(input.bb7Implants, 100.0, 10, 5000);
    input.frs->emplace_back();
    event();
    Add(input.bb7Implants, 100.1, 10, 5000); // No FRS hit
    event();
    Add(input.bb7Betas, 100.2, 10, 500);
    event();
    const auto* time = FairRootManager::Instance()->GetOutFile()->Get<TH1>(
        "Selection_AnyFRS/RandomBackground/implant_beta_dt_signed");
    assert(time && time->GetEntries() == 2);
    assert(time->Integral(1, 500) == 1);
}

void TestCorruptTimes()
{
    const double farFuture = 5e9; // Seconds
    Analysis analysis("Corrupt", false);
    assert(analysis.task->Init() == kSUCCESS);
    const auto* matches = analysis.Get("implant_beta_dt");
    const auto* pairs = analysis.Background("implant_beta_dt_signed");
    double time = 100;
    int expected = 0;
    const auto decay = [&](double corruptTime, bool corruptImplant) {
        time += 10;
        analysis.Implant(time);
        if (corruptTime > 0) corruptImplant ? analysis.Implant(corruptTime) : analysis.Beta(corruptTime);
        analysis.Beta(time + 0.1);
        ++expected;
        if (matches->GetEntries() != expected || pairs->GetEntries() != expected)
        {
            std::cerr << "After a corrupt time of " << corruptTime << " s: expected " << expected << " matches, found "
                      << matches->GetEntries() << "\n";
            assert(false);
        }
    };
    analysis.Beta(farFuture); // Also at the very start of the run
    decay(0, false);
    decay(farFuture, false);
    decay(0, false);
    decay(farFuture, true);
    decay(0, false);
    decay(1, false); // Far in the past
    decay(9.2233720368e9, false); // Within 1 s of the largest 64-bit time
    decay(0, false);
}

// Made-up decays with a known half-life, missed betas and random betas.
void TestHalfLife()
{
    Analysis analysis("HalfLife", true);
    assert(analysis.task->Init() == kSUCCESS);
    constexpr double halfLife = 0.2, implantRate = 0.5, efficiency = 0.3, randomRate = 0.5, duration = 1e5;
    struct Hit
    {
        double time;
        bool implant;
        double gamma;
    };
    std::mt19937_64 random(20261229);
    std::exponential_distribution<double> life(std::log(2) / halfLife);
    std::uniform_real_distribution<double> uniform;
    std::vector<Hit> hits;
    double decays = 0;
    const auto poisson = [&](double rate, auto action) {
        std::exponential_distribution<double> gap(rate);
        for (double time = gap(random); time < duration; time += gap(random)) action(time);
    };
    poisson(implantRate, [&](double time) {
        hits.push_back({time, true, 0});
        const double decay = life(random);
        if (uniform(random) > efficiency) return;
        hits.push_back({time + decay, false, 500});
        if (decay < 0.6) ++decays;
    });
    poisson(randomRate, [&](double time) { hits.push_back({time, false, 1000}); });
    std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.time < b.time; });

    const auto start = std::chrono::steady_clock::now();
    for (const auto& hit : hits) hit.implant ? analysis.Implant(1000 + hit.time) : analysis.Beta(1000 + hit.time, 10, hit.gamma);
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;

    // Check a value against its error, and that the error is small enough to mean something.
    const auto check = [](const char* label, double value, double error, double truth, double maximumError) {
        std::cout << label << ": " << value << " +- " << error << " (true " << truth << ")\n";
        assert(error > 0 && error < maximumError && std::abs(value - truth) < 4 * error);
    };
    std::cout << hits.size() << " events in " << elapsed.count() << " s\n";
    auto* time = analysis.Background("implant_beta_dt_subtracted");
    time->Rebin(10);
    TF1 decay("decay", "[0]*exp(-log(2)*x/[1])", 0, 0.6);
    decay.SetParameters(time->GetMaximum(), 0.3);
    assert(static_cast<int>(time->Fit(&decay, "QN0I")) == 0);
    check("Half-life [s]", decay.GetParameter(1), decay.GetParError(1), halfLife, 0.02);

    double error = 0;
    const double counts = time->IntegralAndError(1, time->GetNbinsX(), error);
    check("Decays", counts, error, decays, 0.05 * decays);

    const auto* gamma = analysis.Background("DEGAS_energy_subtracted");
    const int randomLine = gamma->FindFixBin(1000), ionLine = gamma->FindFixBin(500);
    const auto* raw = analysis.Background("DEGAS_energy_after");
    std::cout << "Gammas after an implant: ion line " << raw->GetBinContent(ionLine) << ", random line "
              << raw->GetBinContent(randomLine) << "\n";
    check("Subtracted ion line", gamma->GetBinContent(ionLine), gamma->GetBinError(ionLine), decays, 0.05 * decays);
    check("Subtracted random line", gamma->GetBinContent(randomLine), gamma->GetBinError(randomLine), 0, 0.05 * decays);
}

void AddIon(double seconds, float z, float aoq)
{
    auto& ion = input.frs->emplace_back();
    ion.SetMetaData(static_cast<Long64_t>(seconds * second), 0, "", 0);
    float none[4] = {};
    ion.SetIDs(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, aoq, 0, z, 0, 0, 0, 0, none, none);
}

void SaveGate(const char* file, double z, double aoq, const char* cutName = "cut_Z41_AoQs2s4")
{
    const double xs[] = {aoq - 0.02, aoq + 0.02, aoq + 0.02, aoq - 0.02, aoq - 0.02};
    const double ys[] = {z - 0.5, z - 0.5, z + 0.5, z + 0.5, z - 0.5};
    TFile output(file, "RECREATE");
    TCutG(cutName, 5, xs, ys).Write();
}

// The table holds what happened, one row per ion, also for ions without decays or identification.
void TestTableRows()
{
    const TString path = "ion_table_rows.root";
    {
        IonCorrelationsNearline task("Rows");
        task.CorrelateTargetStack("BB7");
        task.CorrelateImplantBetas(std::chrono::milliseconds{600});
        task.CorrelateGammas("DEGAS");
        task.SaveIonTable(path.Data());
        assert(task.Init() == kSUCCESS);
        const auto event = [&task] {
            task.Exec("");
            input.Clear();
        };
        Add(input.bb7Betas, 99.9, 10, 400);
        AddGamma(700);
        event();
        Add(input.bb7Implants, 100.0, 10, 5000); // A
        AddIon(100.0, 65, 2.5);
        event();
        Add(input.bb7Implants, 100.1, 10, 6000); // B, without an FRS hit
        event();
        Add(input.bb7Betas, 100.2, 10, 500); // Two hits of one beta event
        Add(input.bb7Betas, 100.2, 10, 550);
        AddGamma(300);
        event();
        Add(input.bb7Implants, 200.0, 20, 7000); // C, no decay and two FRS hits
        AddIon(200.0, 65, 2.5);
        AddIon(200.0, 63, 2.5);
        event();
        task.FinishTask();
    }

    std::unique_ptr<TFile> file(TFile::Open(path));
    auto* ions = file->Get<TTree>("Ions");
    assert(ions && ions->GetEntries() == 3);
    const auto count = [ions](const char* selection) { return ions->GetEntries(selection); };
    // Array columns count once per matching ion here, and once per entry with Draw.
    const auto draw = [ions](const char* what, const char* selection) { return ions->Draw(what, selection, "goff"); };
    assert(count("frs_hits==1 && z41==65 && abs(aoq_s2s4-2.5)<1e-6 && energy==5000 && x==10") == 1);
    assert(count("frs_hits==0 && energy==6000 && z41!=z41") == 1); // Not a number
    assert(count("frs_hits==2 && energy==7000 && z41!=z41 && @beta_dt.size()==0") == 1);
    assert(draw("beta_dt", "energy==5000") == 3);
    assert(draw("beta_dt", "energy==5000 && beta_dt<0 && beta_energy==400") == 1);
    assert(draw("beta_dt", "beta_latest") == 2);
    assert(draw("beta_dt", "beta_latest && energy==6000 && abs(beta_dt-0.1)<1e-6") == 2);
    assert(draw("degas_energy", "energy==5000 && degas_dt<0 && degas_energy==700") == 1);
    assert(draw("degas_energy", "energy==5000 && degas_dt>0 && degas_energy==300") == 1); // Once for both hits
    assert(draw("beta_energy[degas_beta]", "energy==5000 && degas_dt>0") == 1);
    assert(ions->GetV1()[0] == 500);

    IonCorrelationsNearline noBetas("NoBetas");
    noBetas.CorrelateTargetStack("BB7");
    noBetas.CorrelateImplants();
    noBetas.SaveIonTable(path.Data());
    assert(noBetas.Init() != kSUCCESS);
    IonCorrelationsNearline noFolder("NoFolder");
    noFolder.CorrelateTargetStack("BB7");
    noFolder.CorrelateImplantBetas(std::chrono::milliseconds{600});
    noFolder.SaveIonTable("no/such/folder/ions.root");
    assert(noFolder.Init() != kSUCCESS);
}

void Compare(const TH1* expected, const TH1* actual)
{
    assert(expected && actual && expected->GetNcells() == actual->GetNcells());
    assert(expected->GetEntries() > 0);
    bool same = expected->GetEntries() == actual->GetEntries();
    for (int bin = 0; bin < expected->GetNcells(); ++bin)
        same = same && expected->GetBinContent(bin) == actual->GetBinContent(bin)
            && expected->GetBinError(bin) == actual->GetBinError(bin);
    if (!same) std::cerr << "Different: " << expected->GetName() << "\n";
    assert(same);
}

// Gating the saved table must give the same histograms, bin by bin, as gating in the task.
void TestTableGates()
{
    SaveGate("Good.root", 65, 2.50);
    SaveGate("Other.root", 64, 2.46);
    SaveGate("OldName.root", 65, 2.50, "cut_Z_AoQ");
    FrsGate good("Good", "Good.root"), other("Other", "Other.root");

    FairRootManager::Instance()->GetOutFile()->cd(); // The gate files changed the current folder
    IonCorrelationsNearline task("Table");
    task.SetGates({&good, &other});
    task.CorrelateTargetStack("AIDA");
    task.CorrelateImplantBetas(std::chrono::milliseconds{600});
    task.SubtractRandomBackground();
    task.CorrelateGammas("DEGAS");
    task.SaveIonTable("ion_table.root");
    assert(task.Init() == kSUCCESS);

    struct Hit
    {
        double time;
        int strip;
        int species; // Below zero for a beta
        double gamma;
    };
    const float zs[] = {65, 64, 63}, aoqs[] = {2.50, 2.46, 2.43};
    std::mt19937_64 random(20261230);
    std::uniform_real_distribution<double> uniform;
    std::normal_distribution<double> normal;
    std::exponential_distribution<double> life(std::log(2) / 0.2);
    std::vector<Hit> hits;
    for (int i = 0; i < 60000; ++i)
    {
        const double time = 1000 + 20000 * uniform(random);
        const int strip = 100 * uniform(random) / 10, species = 3 * uniform(random);
        hits.push_back({time, strip, species, 0});
        if (uniform(random) < 0.4) hits.push_back({time + life(random), strip, -1, 300. + 100 * species});
        if (uniform(random) < 0.4) hits.push_back({1000 + 20000 * uniform(random), strip, -1, 1000});
    }
    std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.time < b.time; });
    const auto start = std::chrono::steady_clock::now();
    for (const auto& hit : hits)
    {
        if (hit.species < 0)
        {
            Add(input.betas, hit.time, hit.strip, 4000 * uniform(random));
            AddGamma(hit.gamma);
        }
        else
        {
            Add(input.implants, hit.time, hit.strip, 5000 + 500 * normal(random));
            const double chance = uniform(random);
            // FRS_AIDA_WR in the s100 file is 10000 to 20000 ns.
            if (chance > 0.05)
                AddIon(hit.time - 15e-6, zs[hit.species] + 0.2 * normal(random), aoqs[hit.species] + 0.008 * normal(random));
            if (chance > 0.95) AddIon(hit.time - 14e-6, zs[hit.species], aoqs[hit.species]); // Ambiguous
        }
        task.Exec("");
        input.Clear();
    }
    task.FinishTask();
    const auto middle = std::chrono::steady_clock::now();

    const TString macro = TString(gSystem->Getenv("VMCWORKDIR")) + "/macros/util/gate_ion_table.C";
    assert(gROOT->LoadMacro(macro) == 0);
    // A gate file without a cut that c4Root looks for lets every ion pass, so the macro refuses it.
    assert(!gROOT->ProcessLine("gate_ion_table(\"ion_table.root\", \"OldName.root\", \"refused.root\")"));
    assert(gROOT->ProcessLine("gate_ion_table(\"ion_table.root\", \"Good.root,Other.root\", \"gated.root\")"));
    const auto end = std::chrono::steady_clock::now();
    std::cout << hits.size() << " events in " << std::chrono::duration<double>(middle - start).count()
              << " s, gates from the table in " << std::chrono::duration<double>(end - middle).count() << " s\n";

    std::unique_ptr<TFile> gated(TFile::Open("gated.root"));
    auto* events = FairRootManager::Instance()->GetOutFile();
    for (const TString gate : {"Good", "Other"})
        for (const char* name : {"implant_energy", "implant_strip_xy", "beta_energy", "implant_beta_dt",
                                 "RandomBackground/implant_beta_dt_signed", "RandomBackground/implant_beta_dt_subtracted",
                                 "RandomBackground/beta_energy_after", "RandomBackground/beta_energy_before",
                                 "RandomBackground/beta_energy_subtracted", "RandomBackground/DEGAS_energy_after",
                                 "RandomBackground/DEGAS_energy_before", "RandomBackground/DEGAS_energy_subtracted"})
            Compare(events->Get<TH1>("Table_" + gate + "/" + name), gated->Get<TH1>(gate + "/" + name));
}
}

int main()
{
    // detector febex_board febex_channel crystal
    std::ofstream("ion_correlations_test_map.txt") << "1 0 0 0\n";
    TDegasConfiguration::SetDetectorConfigurationFile("ion_correlations_test_map.txt");

    const TString config = TString(gSystem->Getenv("VMCWORKDIR")) + "/config/s100";
    TAidaConfiguration::SetBasePath((config + "/AIDA").Data());
    TCorrelationsConfiguration::SetCorrelationsFile((config + "/correlations.dat").Data());

    FairRunAna run;
    run.SetSink(new FairRootFileSink("ion_correlations_test.root"));
    auto* manager = FairRootManager::Instance();
    EventHeader header;
    manager->Register("EventHeader.", "EventHeader", &header, false);
    manager->RegisterAny("AidaImplantHits", input.implants, false);
    manager->RegisterAny("AidaDecayHits", input.betas, false);
    manager->RegisterAny("BB7FebexImplants", input.bb7Implants, false);
    manager->RegisterAny("BB7FebexDecays", input.bb7Betas, false);
    manager->RegisterAny("FrsHitData", input.frs, false);
    input.degas = new TClonesArray("DegasCalData");
    manager->Register("DegasCalData", "DEGAS", input.degas, false);
    manager->GetOutFile()->cd();

    TestPairs();
    TestIonSelection();
    TestCorruptTimes();
    TestHalfLife();
    TestTableRows();
    TestTableGates();
    std::cout << "All ion correlation tests passed\n";
}
