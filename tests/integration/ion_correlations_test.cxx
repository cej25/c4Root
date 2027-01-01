// Build the ion_correlations_test target and run it in the configured c4Root environment.
#undef NDEBUG
#include <cassert>

#include "AidaHitData.h"
#include "BB7FebexHitData.h"
#include "DecayNoise.h"
#include "DegasCalData.h"
#include "FairRootFileSink.h"
#include "FairRootManager.h"
#include "FairRunAna.h"
#include "FrsHitData.h"
#include "EventHeader.h"
#include "FrsGate.h"
#include "IonCorrelationsNearline.h"
#include "IonCorrelationsOnline.h"
#include "SpillPauses.h"
#include "TAidaConfiguration.h"
#include "TCorrelationsConfiguration.h"
#include "TDegasConfiguration.h"

#include "TClonesArray.h"
#include "TCutG.h"
#include "TFile.h"
#include "TFolder.h"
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
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <string>
#include <thread>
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

    gROOT->cd(); // As after reading a calibration file. The histograms must still go to the output file.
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

// What each noise cut removes, and what it leaves alone.
void TestNoiseCuts()
{
    std::ofstream("noisy_strips.txt") << "# Comment\n\n1 X 30 -1 # noisy\n1 Y 40 -1\n1 X 10 150\n2 X -1 -1\n";
    FairRootManager::Instance()->GetOutFile()->cd();
    Analysis analysis("Cuts", true);
    analysis.task->SkipNoisyEvents(3);
    analysis.task->SkipNoisyStrips("noisy_strips.txt");
    assert(analysis.task->Init() == kSUCCESS);
    for (const int strip : {10, 30, 40, 50}) Add(input.implants, 100.0, strip, 5000);
    analysis.Event();
    const auto* matches = analysis.Get("implant_beta_dt");

    analysis.Beta(100.1, 30); // Noisy X strip
    analysis.Beta(100.1, 40); // Noisy Y strip
    assert(matches->GetEntries() == 0);
    analysis.Beta(100.1, 10); // Has a threshold in the file, but is not marked noisy
    assert(matches->GetEntries() == 1);
    for (const int strip : {10, 50, 60}) Add(input.betas, 100.2, strip, 500);
    analysis.Event(); // Exactly at the limit
    assert(matches->GetEntries() == 3);
    for (const int strip : {10, 50, 60, 30}) Add(input.betas, 100.3, strip, 500);
    analysis.Event(); // Three are left after the noisy strip
    assert(matches->GetEntries() == 5);
    for (const int strip : {10, 50, 60, 70}) Add(input.betas, 100.4, strip, 500);
    AddGamma(700);
    analysis.Event(); // Too many
    assert(matches->GetEntries() == 5);
    assert(analysis.Background("implant_beta_dt_signed")->GetEntries() == 5);
    assert(analysis.Background("DEGAS_energy_after")->GetEntries() == 0);
    Add(input.betas, 100.5, 10, 500);
    input.betas->back().StripXMin = 29; // Touches the noisy strip
    input.betas->back().StripXMax = 30;
    analysis.Event();
    Add(input.betas, 100.5, 10, 500);
    input.betas->back().DSSD = 2; // All of this layer is marked
    analysis.Event();
    assert(matches->GetEntries() == 5);

    auto* file = FairRootManager::Instance()->GetOutFile();
    const auto* events = file->Get<TH1>("Cuts_DecayNoise/decay_hits_per_event");
    assert(events && events->GetEntries() == 4 && events->GetBinContent(3) == 2 && events->GetBinContent(4) == 1);
    const auto* strips = file->Get<TH2>("Cuts_DecayNoise/decay_strip_x");
    assert(strips && strips->GetEntries() == 7 && strips->GetBinContent(strips->FindFixBin(10, 1)) == 3);

    const auto refused = [](const char* name, auto configure) {
        Analysis wrong(name, false);
        configure(*wrong.task);
        return wrong.task->Init() != kSUCCESS;
    };
    std::ofstream("bad_strips.txt") << "1 X\n";
    std::ofstream("no_strips.txt") << "1 X 10 150\n";
    assert(refused("NoLimit", [](auto& task) { task.SkipNoisyEvents(0); }));
    assert(refused("NoFile", [](auto& task) { task.SkipNoisyStrips("missing.txt"); }));
    assert(refused("BadFile", [](auto& task) { task.SkipNoisyStrips("bad_strips.txt"); }));
    assert(refused("NothingMarked", [](auto& task) { task.SkipNoisyStrips("no_strips.txt"); }));
}

// Blocks of noisy strips like those of DSSD 2 in S100: the median of the strips nearby is noisy too.
void TestNoisyBlocks()
{
    std::unique_ptr<TFile> plots(TFile::Open("block_plots.root", "RECREATE"));
    plots->mkdir("Noise")->cd();
    TH2D x("decay_strip_x", "", 512, -0.5, 511.5, 10, 0.5, 10.5), y("decay_strip_y", "", 512, -0.5, 511.5, 10, 0.5, 10.5);
    const auto noisy = [](int strip) {
        return strip <= 30 || (strip >= 265 && strip <= 287 && strip % 2 == 1) || (strip >= 289 && strip <= 318) || strip == 100;
    };
    int expected = 0;
    for (int strip = 0; strip < 384; ++strip)
    {
        const double beamSpot = 1500 * std::exp(-std::pow((strip - 180) / 15., 2)); // Real decays
        x.SetBinContent(strip + 1, 2, 200 + beamSpot + (noisy(strip) ? 40000 : 0));
        expected += noisy(strip);
    }
    x.Write();
    y.Write();
    plots.reset();
    for (const char* file : {"blocks.txt", "no_blocks.txt"}) gSystem->Unlink(file);
    assert(gROOT->ProcessLine("find_noisy_strips(\"block_plots.root\", \"Noise\", \"blocks.txt\")") == expected);
    assert(gROOT->ProcessLine("find_noisy_strips(\"block_plots.root\", \"Noise\", \"no_blocks.txt\", 5, 0)") < expected);
}

// The time hidden by skipped events, seen from the implants.
void TestHiddenTime()
{
    struct Hit
    {
        Long64_t time;
        int dssd = 1, minX = 1, maxX = 1, minY = 1, maxY = 1;
    };
    auto* directory = FairRootManager::Instance()->GetOutFile()->mkdir("HiddenTime");
    DecayNoise noise;
    noise.SetMaximumHits(1);
    noise.Book(directory, 1000000000, 1000000); // Window 1 s, so slices of 20 ms, and a gap of 1 ms
    for (Long64_t second = 100; second < 200; ++second)
    {
        const Long64_t start = second * 1000000000;
        noise.CountImplant(Hit{start + 1000});
        // From 101 to 109 ms, or 100 to 110 ms with the gaps: half a slice
        std::vector<Hit> hits = {{start + 101000000}, {start + 109000000}};
        noise.Clean(hits);
        assert(hits.empty());
        hits = {{start + 104000000}, {start + 105000000}}; // Already hidden
        noise.Clean(hits);
        hits = {{start + 600000000}}; // Not skipped
        noise.Clean(hits);
        assert(hits.size() == 1);
    }
    noise.Finish();
    const auto* share = directory->Get<TH1>("skipped_time_share");
    assert(share);
    for (int bin = 1; bin <= share->GetNbinsX(); ++bin)
    {
        const double time = share->GetBinCenter(bin);
        const double expected = std::abs(time - 0.1) < 1e-6 ? 0.5 : std::abs(time + 0.9) < 1e-6 ? 0.495 : 0;
        assert(std::abs(share->GetBinContent(bin) - expected) < 1e-9);
    }
}

// Made-up decays under bursts of noise and two noisy strips. The cuts must keep the decays and the half-life.
void TestNoisyDecays()
{
    constexpr double halfLife = 0.2, efficiency = 0.3, duration = 2e4;
    constexpr int positions = 100, noisyStrips[] = {33, 71};
    struct Hit
    {
        double time;
        int strip;
        bool implant;
        int burst; // Number of hits, zero for a single hit
    };
    std::mt19937_64 random(20261231);
    std::uniform_real_distribution<double> uniform;
    std::uniform_int_distribution<int> position(0, positions - 1);
    std::exponential_distribution<double> life(std::log(2) / halfLife);
    std::vector<Hit> hits;
    double decays = 0;
    const auto poisson = [&](double rate, auto action) {
        std::exponential_distribution<double> gap(rate);
        for (double time = gap(random); time < duration; time += gap(random)) action(1000 + time);
    };
    poisson(5, [&](double time) {
        const int strip = position(random);
        hits.push_back({time, strip, true, 0});
        const double decay = life(random);
        if (uniform(random) > efficiency) return;
        hits.push_back({time + decay, strip, false, 0});
        if (decay < 0.6 && strip != noisyStrips[0] && strip != noisyStrips[1]) ++decays;
    });
    poisson(5, [&](double time) { hits.push_back({time, position(random), false, 0}); });
    for (const int strip : noisyStrips) poisson(5, [&](double time) { hits.push_back({time, strip, false, 0}); });
    // Groups of 20 events with 40 hits each, within 20 ms
    poisson(0.1, [&](double time) {
        for (int i = 0; i < 20; ++i) hits.push_back({time + 0.02 * uniform(random), 0, false, 40});
    });
    std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.time < b.time; });

    const auto run = [&](const std::string& name, auto configure) {
        FairRootManager::Instance()->GetOutFile()->cd();
        auto analysis = std::make_unique<Analysis>(name, false);
        analysis->task->PlotDecayNoise();
        configure(*analysis->task);
        assert(analysis->task->Init() == kSUCCESS);
        std::mt19937_64 noise(1);
        for (const auto& hit : hits)
        {
            for (int i = 0; i < std::max(1, hit.burst); ++i)
                Add(hit.implant ? input.implants : input.betas, hit.time, hit.burst ? position(noise) : hit.strip, 500);
            analysis->Event();
        }
        analysis->task->FinishTask();
        return analysis;
    };
    const auto report = [&](const Analysis& analysis) {
        double error = 0;
        const auto* time = analysis.Background("implant_beta_dt_subtracted");
        const auto* pairs = analysis.Background("implant_beta_dt_signed");
        const double counts = time->IntegralAndError(1, time->GetNbinsX(), error);
        std::cout << analysis.name << ": pairs before " << pairs->Integral(1, 500) << ", after " << pairs->Integral(501, 1000)
                  << ", difference " << counts << " +- " << error << " (true " << decays << ")\n";
        return std::make_pair(counts, error);
    };

    const auto [allCounts, allError] = report(*run("NoCuts", [](auto&) {}));
    const auto limited = run("EventCut", [](auto& task) { task.SkipNoisyEvents(10); });
    report(*limited);

    // The macro finds the two noisy strips in the run with the event cut.
    TFile::Open("noise_plots.root", "RECREATE");
    std::unique_ptr<TFile> plots(static_cast<TFile*>(gFile));
    plots->mkdir("Noise")->cd();
    for (const char* side : {"x", "y"})
        FairRootManager::Instance()->GetOutFile()->Get<TH2>(TString::Format("EventCut_DecayNoise/decay_strip_%s", side))->Write();
    plots.reset();
    gSystem->Unlink("found_strips.txt");
    assert(gROOT->ProcessLine("find_noisy_strips(\"noise_plots.root\", \"Noise\", \"found_strips.txt\")") == 4); // X and Y

    const auto clean = run("BothCuts", [](auto& task) {
        task.SkipNoisyEvents(10);
        task.SkipNoisyStrips("found_strips.txt");
    });
    const auto [counts, error] = report(*clean);
    assert(error < 0.5 * allError);
    assert(std::abs(counts - decays) < 4 * error);
    auto* time = clean->Background("implant_beta_dt_subtracted");
    time->Rebin(10);
    TF1 decay("decay", "[0]*exp(-log(2)*x/[1])", 0, 0.6);
    decay.SetParameters(time->GetMaximum(), 0.3);
    assert(static_cast<int>(time->Fit(&decay, "QN0I")) == 0);
    std::cout << "Half-life with both cuts [s]: " << decay.GetParameter(1) << " +- " << decay.GetParError(1) << "\n";
    assert(decay.GetParError(1) < 0.02 && std::abs(decay.GetParameter(1) - halfLife) < 4 * decay.GetParError(1));
}

// The open times against a direct look at each time, with random spills, data gaps and corrupt times.
void TestOpenTimes()
{
    constexpr Long64_t ms = 1000000;
    std::mt19937_64 random(1);
    std::uniform_real_distribution<double> uniform;
    SpillPauses pauses;
    pauses.SetMargins(100 * ms, 300 * ms);
    std::vector<Long64_t> implants;
    const auto recorded = [](Long64_t time) { // In ms. No data from 60 to 70 s
        return time >= 10000 && time <= 100000 && (time <= 60000 || time >= 70000);
    };
    for (Long64_t time = 10000; time <= 100000; time += 10)
    {
        if (!recorded(time)) continue;
        pauses.AddEvent(time * ms);
        if (time % 5000 == 0) pauses.AddEvent(uniform(random) < 0.5 ? 1 : 5000000000000 * ms); // Corrupt
        if (time % 3300 < 1300 && uniform(random) < 0.1)
        {
            implants.push_back(time);
            pauses.AddImplant(time * ms);
        }
    }
    const auto open = [&](Long64_t time) {
        return recorded(time) && std::none_of(implants.begin(), implants.end(), [time](Long64_t implant) {
            return time >= implant - 100 && time <= implant + 300;
        });
    };
    for (std::size_t i = 0; i < implants.size(); i += 20)
    {
        const auto ranges = pauses.OpenTimes(implants[i] * ms, 15000 * ms);
        for (Long64_t time = 1; time < 15000; time += 7)
        {
            // Skip the edges, where rounding decides
            const bool after = open(implants[i] + time), before = open(implants[i] - time);
            if (after != open(implants[i] + time + 1) || after != open(implants[i] + time - 1)
                || before != open(implants[i] - time + 1) || before != open(implants[i] - time - 1)) continue;
            assert(SpillPauses::Contains(ranges, time / 1e3) == (after && before));
        }
    }
    assert(!pauses.IsClosed((implants.front() - 101) * ms) && pauses.IsClosed((implants.front() - 99) * ms));
    assert(!pauses.IsClosed((implants.back() + 301) * ms) && pauses.IsClosed((implants.back() + 299) * ms));
}

// Spills of one second every three seconds: which pairs are kept.
void TestBetweenSpills()
{
    FairRootManager::Instance()->GetOutFile()->cd();
    Analysis analysis("Spills", true);
    analysis.task->CorrelateImplantBetas(std::chrono::seconds{4});
    analysis.task->UseDecaysBetweenSpills();
    assert(analysis.task->Init() == kSUCCESS);
    struct Hit
    {
        double time;
        bool implant;
        int strip;
        double gamma;
    };
    std::vector<Hit> hits;
    for (int spill = 0; spill < 10; ++spill)
        for (int i = 0; i <= 10; ++i) hits.push_back({100 + 3. * spill + 0.1 * i, true, 200 + i, 0});
    for (int i = 0; i < 300; ++i) hits.push_back({100 + 0.1 * i + 0.05, false, 300, 0}); // Data are recorded
    hits.push_back({112.5, true, 10, 0}); // The implant, in the spill from 112 to 113 s. Open: 110.3-111.9 and 113.3-114.9 s
    hits.push_back({113.2, false, 10, 1}); // Too soon after the spill
    hits.push_back({113.35, false, 10, 400}); // 0.85 s, mirror at 111.65 s
    hits.push_back({114.5, false, 10, 500}); // 2 s, mirror at 110.5 s
    hits.push_back({114.95, false, 10, 2}); // 2.45 s, just before the next spill
    hits.push_back({115.5, false, 10, 3}); // In the next spill
    hits.push_back({111.0, false, 10, 600}); // -1.5 s, mirror at 114 s
    hits.push_back({111.95, false, 10, 4}); // Just before the spill
    std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.time < b.time; });
    for (const auto& hit : hits) hit.implant ? analysis.Implant(hit.time, hit.strip) : analysis.Beta(hit.time, hit.strip, hit.gamma);
    analysis.task->FinishTask();

    const auto* time = analysis.Background("implant_beta_dt_signed");
    assert(time->GetEntries() == 3 && time->Integral(1, 500) == 1);
    for (const double expected : {-1.5, 0.85, 2.}) assert(time->Integral(time->FindFixBin(expected - 1e-6), time->FindFixBin(expected + 1e-6)) == 1);
    assert(analysis.Get("implant_beta_dt")->GetEntries() == 2);
    const auto* gamma = analysis.Background("DEGAS_energy_subtracted");
    assert(gamma->GetEntries() == 3 && gamma->GetBinContent(gamma->FindFixBin(600)) == -1
           && gamma->GetBinContent(gamma->FindFixBin(400)) == 1 && gamma->GetBinContent(gamma->FindFixBin(500)) == 1);
    assert(analysis.Background("open_implants")->GetEntries() == 111);

    Analysis wrong("NegativeMargin", false);
    wrong.task->UseDecaysBetweenSpills(std::chrono::milliseconds{-1});
    assert(wrong.task->Init() != kSUCCESS);
}

struct SpillHit
{
    double time;
    int strip;
    bool implant;
};

// A pulsed beam like that of S100. AIDA loses 60% of the decays in a spill, and has more noise then.
std::vector<SpillHit> MakeSpills(double duration, double halfLife, double efficiency, int positions, double implantRate,
                                  double noiseRate)
{
    std::mt19937_64 random(20270101);
    std::uniform_real_distribution<double> uniform;
    std::uniform_int_distribution<int> position(0, positions - 1);
    std::exponential_distribution<double> life(std::log(2) / halfLife);
    std::vector<SpillHit> hits;
    const auto inSpill = [](double time) { return std::fmod(time, 3.3) < 1.3; };
    const auto poisson = [&](double rate, auto action) {
        std::exponential_distribution<double> gap(rate);
        for (double time = gap(random); time < duration; time += gap(random)) action(time);
    };
    const auto decay = [&](double time, int strip) {
        if (!inSpill(time) || uniform(random) < 0.4) hits.push_back({1000 + time, strip, false});
    };
    poisson(implantRate, [&](double time) {
        if (!inSpill(time)) return;
        const int strip = position(random);
        hits.push_back({1000 + time, strip, true});
        if (uniform(random) < efficiency) decay(time + life(random), strip);
    });
    poisson(noiseRate, [&](double time) { decay(time, position(random)); });
    poisson(2 * noiseRate, [&](double time) { if (inSpill(time)) decay(time, position(random)); });
    std::sort(hits.begin(), hits.end(), [](const SpillHit& a, const SpillHit& b) { return a.time < b.time; });
    return hits;
}

// The table must give the same histograms as the task, also between spills.
void TestSpillTable()
{
    FairRootManager::Instance()->GetOutFile()->cd();
    FrsGate good("Good", "Good.root");
    IonCorrelationsNearline task("SpillTable");
    FairRootManager::Instance()->GetOutFile()->cd();
    task.SetGates({&good});
    task.CorrelateTargetStack("AIDA");
    task.CorrelateImplantBetas(std::chrono::seconds{10});
    task.UseDecaysBetweenSpills();
    task.CorrelateGammas("DEGAS");
    task.SaveIonTable("spill_table.root");
    assert(task.Init() == kSUCCESS);
    int number = 0;
    for (const auto& hit : MakeSpills(1000, 2, 0.3, 50, 20, 2.5))
    {
        Add(hit.implant ? input.implants : input.betas, hit.time, hit.strip, 500);
        if (hit.implant) AddIon(hit.time - 15e-6, ++number % 2 ? 65 : 64, 2.5);
        else AddGamma(300);
        task.Exec("");
        input.Clear();
    }
    task.FinishTask();
    // Without the option, these tables must not be mixed with that one.
    {
        FairRootManager::Instance()->GetOutFile()->cd();
        Analysis all("AllDecays", true);
        all.task->CorrelateImplantBetas(std::chrono::seconds{10});
        all.task->SaveIonTable("mixed_1.root");
        assert(all.task->Init() == kSUCCESS);
        all.Implant(100);
        all.task->FinishTask();
    }
    gSystem->CopyFile("spill_table.root", "mixed_2.root", true);
    assert(!gROOT->ProcessLine("gate_ion_table(\"mixed_*.root\", \"Good.root\", \"refused.root\")"));
    assert(gROOT->ProcessLine("gate_ion_table(\"spill_table.root\", \"Good.root\", \"spill_gated.root\")"));
    std::unique_ptr<TFile> gated(TFile::Open("spill_gated.root"));
    auto* events = FairRootManager::Instance()->GetOutFile();
    for (const char* name : {"implant_energy", "beta_energy", "implant_beta_dt", "RandomBackground/implant_beta_dt_signed",
                             "RandomBackground/implant_beta_dt_subtracted", "RandomBackground/open_implants",
                             "RandomBackground/decays_per_implant", "RandomBackground/beta_energy_after",
                             "RandomBackground/beta_energy_before", "RandomBackground/beta_energy_subtracted",
                             "RandomBackground/DEGAS_energy_after", "RandomBackground/DEGAS_energy_before",
                             "RandomBackground/DEGAS_energy_subtracted"})
        Compare(events->Get<TH1>(TString("SpillTable_Good/") + name), gated->Get<TH1>(TString("Good/") + name));
}

// The half-life and the number of decays must come out right, although part of the time is left out.
void TestSpillHalfLife()
{
    constexpr double halfLife = 2, efficiency = 0.3, window = 15;
    // Few ions per position, because the decays of other ions follow the spills and are not quite subtracted.
    const auto hits = MakeSpills(40000, halfLife, efficiency, 3000, 24, 15);
    for (const bool betweenSpills : {false, true})
    {
        FairRootManager::Instance()->GetOutFile()->cd();
        Analysis analysis(betweenSpills ? "BetweenSpills" : "AllTimes", false);
        analysis.task->CorrelateImplantBetas(std::chrono::seconds{15});
        if (betweenSpills) analysis.task->UseDecaysBetweenSpills();
        assert(analysis.task->Init() == kSUCCESS);
        const auto start = std::chrono::steady_clock::now();
        for (const auto& hit : hits) hit.implant ? analysis.Implant(hit.time, hit.strip) : analysis.Beta(hit.time, hit.strip);
        analysis.task->FinishTask();
        const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;

        auto* time = analysis.Background("implant_beta_dt_subtracted");
        const double implants = analysis.Get("implant_energy")->GetEntries();
        const auto fit = [&](TH1* histogram, double scale) {
            TF1 decay("decay", "[0]*exp(-log(2)*x/[1])", 0, window);
            decay.SetParameters(histogram->GetMaximum(), halfLife * 1.5);
            assert(static_cast<int>(histogram->Fit(&decay, "QN0I")) == 0);
            std::cout << analysis.name << " " << histogram->GetName() << ": half-life " << decay.GetParameter(1) << " +- "
                      << decay.GetParError(1) << " s (true " << halfLife << "), decays seen per implant "
                      << decay.GetParameter(0) * decay.GetParameter(1) / std::log(2) / histogram->GetBinWidth(1) / scale
                      << " (true " << efficiency << "), chi2/ndf " << decay.GetChisquare() / decay.GetNDF() << "\n";
            return std::make_pair(decay.GetParameter(1), decay.GetParError(1));
        };
        std::cout << hits.size() << " events in " << elapsed.count() << " s\n";
        if (!betweenSpills)
        {
            fit(time, implants); // Comes out too long
            continue;
        }
        // Bins that are hardly open stay empty.
        const auto* perImplant = analysis.Background("decays_per_implant");
        assert(perImplant->GetBinContent(perImplant->FindFixBin(3.3)) == 0 && perImplant->GetBinError(perImplant->FindFixBin(3.3)) == 0);
        const auto [value, error] = fit(analysis.Background("decays_per_implant"), 1);
        assert(error < 0.03 && std::abs(value - halfLife) < 4 * error);

        // The same with fewer bins, where both histograms are added up before dividing.
        time->Rebin(10);
        auto* open = analysis.Background("open_implants");
        open->Rebin(10);
        time->Divide(open);
        fit(time, 0.1);
    }
}

TH1* FindOnline(const TString& folder, const TString& histogram)
{
    auto* folders = static_cast<TFolder*>(FairRootManager::Instance()->GetObject("Histograms"));
    auto* directory = dynamic_cast<TDirectory*>(folders->FindObject(folder));
    assert(directory);
    return directory->Get<TH1>(histogram);
}

// The value of an expression of the macro under test.
Long64_t Live(const char* expression)
{
    int error = 0;
    const auto value = gROOT->ProcessLine(expression, &error);
    assert(error == 0);
    return value;
}

const std::vector<TString> kSpillSpectra = {
    "implant_energy", "implant_strip_xy", "beta_energy", "implant_beta_dt", "RandomBackground/implant_beta_dt_signed",
    "RandomBackground/implant_beta_dt_subtracted", "RandomBackground/open_implants", "RandomBackground/decays_per_implant",
    "RandomBackground/beta_energy_after", "RandomBackground/beta_energy_before", "RandomBackground/beta_energy_subtracted",
    "RandomBackground/DEGAS_energy_after", "RandomBackground/DEGAS_energy_before", "RandomBackground/DEGAS_energy_subtracted"};

// New gates on the files of an online run that is still going must give the spectra of a run that had them from the start.
void TestLiveTable(bool betweenSpills)
{
    namespace fs = std::filesystem;
    const TString name = betweenSpills ? "LiveSpills" : "Live";
    for (const char* folder : {"live_ions", "live_gates"}) fs::remove_all(folder);
    fs::create_directory("live_gates");
    FrsGate good("Good", "Good.root"), other("Other", "Other.root");
    const auto configure = [&](IonCorrelationsOnline& task) {
        task.SetGates({&good, &other});
        task.CorrelateTargetStack("AIDA");
        task.CorrelateImplantBetas(std::chrono::seconds{10});
        betweenSpills ? task.UseDecaysBetweenSpills() : task.SubtractRandomBackground();
        task.CorrelateGammas("DEGAS");
    };
    IonCorrelationsOnline plain(name + "Without"), task(name);
    configure(plain);
    configure(task);
    task.SaveLiveIonTable("live_ions", 1000, std::chrono::milliseconds{20});
    assert(plain.Init() == kSUCCESS && task.Init() == kSUCCESS);

    Live("LiveIonGates* live = new LiveIonGates(\"live_ions\", \"live_gates\")");
    const auto hits = MakeSpills(3000, 2, 0.3, 50, 20, 2.5);
    int number = 0;
    std::size_t step = 0;
    for (const auto& hit : hits)
    {
        Add(hit.implant ? input.implants : input.betas, hit.time, hit.strip, 500);
        if (hit.implant) ++number % 2 ? AddIon(hit.time - 15e-6, 65, 2.5) : AddIon(hit.time - 15e-6, 64, 2.46);
        else AddGamma(300);
        plain.Exec("");
        task.Exec("");
        input.Clear();
        ++step;
        // Two seconds old, because a younger file may still be written
        const auto addGate = [](const char* gate) {
            fs::copy_file(gate, fs::path("live_gates") / gate);
            fs::last_write_time(fs::path("live_gates") / gate, fs::file_time_type::clock::now() - std::chrono::seconds{5});
        };
        if (step == hits.size() / 4) addGate("Good.root");
        if (step == hits.size() / 2) addGate("Other.root");
        if (step % (hits.size() / 10) == 0) Live("live->Update()");
    }
    const auto tablesInRun = Live("live->Tables()");
    plain.FinishTask();
    task.FinishTask();
    Live("live->Update()");
    Live("live->Print()");
    const auto tables = Live("live->Tables()");
    std::cout << name << ": " << tables << " tables, " << tablesInRun << " of them read during the run\n";
    assert(tablesInRun > 3 && tables > tablesInRun);

    const auto compareAll = [&](const TString& gate) {
        auto* gated = reinterpret_cast<TDirectory*>(Live("live->Spectra()"))->Get<TDirectory>(gate);
        assert(gated);
        for (const auto& histogram : kSpillSpectra)
        {
            const auto* expected = FindOnline(name + "_" + gate, histogram);
            if (!expected) assert(!betweenSpills); // open_implants and decays_per_implant
            else Compare(expected, gated->Get<TH1>(histogram));
            if (expected) Compare(FindOnline(name + "Without_" + gate, histogram), expected);
        }
    };
    compareAll("Good");
    compareAll("Other");

    // The macro for saved tables reads them too.
    assert(Live("gate_ion_table(\"live_ions/ions_*.root\", \"Good.root\", \"live_gated.root\")"));
    std::unique_ptr<TFile> saved(TFile::Open("live_gated.root"));
    Compare(FindOnline(name + "_Good", "beta_energy"), saved->Get<TH1>("Good/beta_energy"));

    // A changed gate starts again, a removed one goes, and a useless one is refused.
    const auto old = fs::file_time_type::clock::now() - std::chrono::seconds{4};
    fs::copy_file("Other.root", "live_gates/Good.root", fs::copy_options::overwrite_existing);
    fs::last_write_time("live_gates/Good.root", old);
    fs::remove("live_gates/Other.root");
    fs::copy_file("OldName.root", "live_gates/OldName.root");
    fs::last_write_time("live_gates/OldName.root", old);
    assert(Live("live->Update()"));
    assert(!Live("live->Update()"));
    auto* spectra = reinterpret_cast<TDirectory*>(Live("live->Spectra()"));
    Compare(FindOnline(name + "_Other", "beta_energy"), spectra->Get<TH1>("Good/beta_energy"));
    assert(!spectra->Get("Other") && !spectra->Get("OldName"));
    Live("delete live");
}

// What can go wrong with the disk must not change the spectra or stop the run.
void TestLiveTableProblems()
{
    namespace fs = std::filesystem;
    const auto run = [](const char* name, const std::string& folder, std::size_t megabytes, int noise, bool removeFolder = false) {
        IonCorrelationsOnline task(name);
        task.RequireFrs(false);
        task.CorrelateTargetStack("AIDA");
        task.CorrelateImplantBetas(std::chrono::milliseconds{600});
        task.SubtractRandomBackground();
        task.SaveLiveIonTable(folder, megabytes, std::chrono::milliseconds{5});
        assert(task.Init() == kSUCCESS);
        for (int i = 0; i < 20000; ++i)
        {
            if (removeFolder && i == 5000) fs::remove_all(folder);
            Add(input.implants, 100 + i, i % 100, 500);
            task.Exec("");
            input.Clear();
            Add(input.betas, 100.1 + i, i % 100, 500);
            task.Exec("");
            input.Clear();
        }
        for (int i = 0; i < noise; ++i) // One ion under a burst of noise
        {
            if (i == 0) Add(input.implants, 30000, 5, 500);
            Add(input.betas, 30000.1 + i * 1e-6, 5, 500);
            task.Exec("");
            input.Clear();
        }
        task.FinishTask();
        assert(FindOnline(TString(name) + "_NoFRS", "implant_beta_dt")->GetEntries() == 20000 + noise);
    };
    // No folder, and a folder that stops taking files during the run
    std::ofstream("not_a_folder") << "x";
    run("LiveNoFolder", "not_a_folder/ions", 10, 0);
    run("LiveFolderGone", "live_gone", 10, 0, true);
    assert(!fs::exists("live_gone"));

    // Only the newest files stay, and files of others are not touched.
    fs::remove_all("live_limit");
    fs::create_directory("live_limit");
    std::ofstream("live_limit/ions_mine.root") << "x";
    std::ofstream("live_limit/ions_20200101-000000_20200101-000000-1-1_00000.root") << std::string(900000, 'x');
    run("LiveLimit", "live_limit", 1, 6000);
    std::size_t bytes = 0, files = 0;
    for (const auto& entry : fs::directory_iterator("live_limit"))
    {
        bytes += entry.file_size();
        ++files;
        assert(entry.path().extension() == ".root"); // No half-written ones
    }
    assert(files > 3 && bytes < 1000100);
    assert(fs::exists("live_limit/ions_mine.root"));
    assert(!fs::exists("live_limit/ions_20200101-000000_20200101-000000-1-1_00000.root"));

    IonCorrelationsNearline nearline("LiveNearline");
    nearline.RequireFrs(false);
    nearline.CorrelateTargetStack("AIDA");
    nearline.CorrelateImplantBetas(std::chrono::milliseconds{600});
    nearline.SaveLiveIonTable("live_limit");
    assert(nearline.Init() != kSUCCESS);
}

// The time that the live table takes, at the rates of S100 in a spill.
void TestLiveTableSpeed()
{
    std::mt19937_64 random(1);
    std::uniform_real_distribution<double> uniform;
    std::vector<SpillHit> hits;
    constexpr double duration = 20;
    for (int i = 0; i < 540 * duration; ++i) hits.push_back({100 + duration * uniform(random), int(128 * uniform(random)), true});
    for (int i = 0; i < 45000 * duration; ++i) hits.push_back({100 + duration * uniform(random), int(128 * uniform(random)), false});
    std::sort(hits.begin(), hits.end(), [](const SpillHit& a, const SpillHit& b) { return a.time < b.time; });
    for (const int mode : {0, 1, 2})
    {
        IonCorrelationsOnline task(TString::Format("LiveSpeed%d", mode));
        task.RequireFrs(false);
        task.CorrelateTargetStack("AIDA");
        task.CorrelateImplantBetas(std::chrono::seconds{5});
        if (mode > 0) task.SubtractRandomBackground();
        if (mode > 1) task.SaveLiveIonTable("live_speed", 1000, std::chrono::seconds{1});
        assert(task.Init() == kSUCCESS);
        double longest = 0;
        const auto start = std::chrono::steady_clock::now();
        for (const auto& hit : hits)
        {
            Add(hit.implant ? input.implants : input.betas, hit.time, hit.strip, 500);
            auto& stored = (hit.implant ? input.implants : input.betas)->back();
            stored.StripYMin = stored.StripYMax = stored.StripY = int(hit.time * 1e6) % 128;
            const auto before = std::chrono::steady_clock::now();
            task.Exec("");
            longest = std::max(longest, std::chrono::duration<double>(std::chrono::steady_clock::now() - before).count());
            input.Clear();
        }
        const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
        task.FinishTask();
        std::cout << (mode == 0 ? "Matching only" : mode == 1 ? "With random background" : "With the live ion table") << ": "
                  << elapsed.count() / duration << " s per second of beam, longest event " << longest * 1000 << " ms\n";
    }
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
    TestNoiseCuts();
    const TString macro = TString(gSystem->Getenv("VMCWORKDIR")) + "/macros/util/find_noisy_strips.C";
    assert(gROOT->LoadMacro(macro) == 0);
    TestNoisyBlocks();
    TestHiddenTime();
    TestNoisyDecays();
    TestOpenTimes();
    TestBetweenSpills();
    TestSpillTable();
    TestSpillHalfLife();

    auto* histograms = new TFolder("Histograms", "Histograms");
    manager->Register("Histograms", "Histogram Folder", histograms, false);
    const TString liveMacro = TString(gSystem->Getenv("VMCWORKDIR")) + "/macros/util/live_ion_gates.C";
    assert(gROOT->LoadMacro(liveMacro) == 0);
    TestLiveTable(false);
    TestLiveTable(true);
    TestLiveTableProblems();
    TestLiveTableSpeed();
    std::cout << "All ion correlation tests passed\n";
}
