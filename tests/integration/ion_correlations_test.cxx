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
#include "IonCorrelationsNearline.h"
#include "TDegasConfiguration.h"

#include "TClonesArray.h"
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
}

int main()
{
    // detector febex_board febex_channel crystal
    std::ofstream("ion_correlations_test_map.txt") << "1 0 0 0\n";
    TDegasConfiguration::SetDetectorConfigurationFile("ion_correlations_test_map.txt");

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
    std::cout << "All ion correlation tests passed\n";
}
