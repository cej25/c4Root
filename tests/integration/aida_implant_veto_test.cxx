// Build the aida_implant_veto_test target and run it in the configured c4Root environment.
// Without arguments it checks ImplantVeto. With "random <veto, or -1 for none>" it prints the hits of
// made-up events, to compare two versions of the code.
#undef NDEBUG
#include <cassert>

#include "AidaCal2Hit.h"
#include "AidaData.h"
#include "AidaHitData.h"
#include "AidaUnpack2Cal.h"
#include "EventHeader.h"
#include "FairRootManager.h"
#include "FairRunAna.h"
#include "TAidaConfiguration.h"

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace
{
constexpr ULong64_t kStart = 1700000000000000000ULL;

struct Aida
{
    std::vector<AidaUnpackAdcItem>* words = new std::vector<AidaUnpackAdcItem>;
    std::vector<AidaUnpackScalerItem>* scalers = new std::vector<AidaUnpackScalerItem>;
    EventHeader header;
    AidaUnpack2Cal calibrate;
    AidaCal2Hit match;
    const std::vector<AidaHit>* implants = nullptr;
    const std::vector<AidaHit>* decays = nullptr;

    // One DSSD of normal size. A negative veto leaves ImplantVeto out.
    Aida(double veto, int hugeThreshold)
    {
        const std::string folder = "aida_implant_veto_test_" + std::to_string(getpid());
        std::filesystem::create_directory(folder);
        std::ofstream file(folder + "/AIDA.txt");
        file << "FEEs: 4\nDSSDs: 1\nWide: false\nucesb: true\nEventWindow: 2200\nFrontBackWindow: 4400\n"
                "FrontBackEnergyH: 1000\nFrontBackEnergyL: 350\nAnalysis:\n- ReduceNoise: false\n"
                "- ClusterImplants: true\n- ClusterDecays: false\n- Calibrate: false\n- ParallelCalibrate: false\n"
                "- HugeThreshold: " << hugeThreshold << "\n- PulserThreshold: 200\n";
        if (veto >= 0) file << "- ImplantVeto: " << veto << '\n';
        file << "DSSD: 1\n- Top: 1\n- Bottom: 3\n- Left: 2\n- Right: 4\n- X: Junction\n- Y: Ohmic\n";
        file.close();
        TAidaConfiguration::SetBasePath(folder);
        TAidaConfiguration::Create();
        std::filesystem::remove_all(folder);

        auto* manager = FairRootManager::Instance();
        manager->Register("EventHeader.", "EventHeader", &header, false);
        manager->RegisterAny("AidaAdcData", words, false);
        manager->RegisterAny("AidaScalerData", scalers, false);
        calibrate.SetOnline(true);
        match.SetOnline(true);
        assert(calibrate.Init() == kSUCCESS && match.Init() == kSUCCESS);
        implants = manager->InitObjectAs<const std::vector<AidaHit>*>("AidaImplantHits");
        decays = manager->InitObjectAs<const std::vector<AidaHit>*>("AidaDecayHits");
        assert(implants && decays);
    }

    // A word of an X (FEE 4) or Y (FEE 1) strip. The raw time is later when the ASIC had others to read first.
    void Add(bool x, int channel, ULong64_t time, int size, bool implant = false, ULong64_t delay = 0)
    {
        words->emplace_back().SetAll(time + delay, time, 0, x ? 4 : 1, channel, implant, 32768 + (x ? -size : size));
    }

    // The same energy in one X and one Y strip
    void AddHit(int channel, ULong64_t time, int size = 1000, bool implant = false)
    {
        Add(true, channel, time, size, implant);
        Add(false, channel, time + 200, size, implant);
    }

    void Process()
    {
        calibrate.Exec("");
        match.Exec("");
        words->clear();
    }

    // Decay times after kStart
    std::vector<Long64_t> Times() const
    {
        std::vector<Long64_t> times;
        for (const auto& hit : *decays) times.push_back(hit.Time - Long64_t(kStart));
        return times;
    }
};

using Times = std::vector<Long64_t>;

// 0.5 ms with an implant at 200 us, and decays before, near and after it
void FillLongEvent(Aida& aida)
{
    aida.AddHit(5, kStart);
    aida.AddHit(6, kStart + 185000);
    aida.AddHit(7, kStart + 195000);
    aida.AddHit(8, kStart + 200000, 5000, true);
    aida.AddHit(9, kStart + 202000);
    aida.AddHit(10, kStart + 215000);
    aida.AddHit(11, kStart + 500000);
}

void TestWithoutVeto()
{
    Aida aida(-1, 400);
    FillLongEvent(aida);
    aida.Process();
    assert(aida.implants->size() == 1 && aida.decays->empty());

    aida.AddHit(5, kStart);
    aida.Process();
    assert(aida.implants->empty() && aida.Times() == Times{0});
}

void TestVeto()
{
    Aida aida(10000, 400);
    FillLongEvent(aida);
    aida.Process();
    assert(aida.implants->size() == 1 && aida.implants->front().Time == Long64_t(kStart + 200000));
    assert((aida.Times() == Times{0, 185000, 215000, 500000}));

    // An event without an implant word does not change, and the last veto is forgotten.
    aida.AddHit(9, kStart + 202000);
    aida.Process();
    assert(aida.implants->empty() && aida.Times() == Times{202000});

    // An implant word in one strip only gives no implant hit, but still drops the decays around it.
    aida.Add(true, 8, kStart + 200000, 5000, true);
    aida.AddHit(9, kStart + 202000);
    aida.AddHit(10, kStart + 215000);
    aida.Process();
    assert(aida.implants->empty() && aida.Times() == Times{215000});

    // Two implants with overlapping vetoes, not in time order
    aida.AddHit(20, kStart + 115000, 5000, true);
    aida.AddHit(21, kStart + 100000, 5000, true);
    aida.AddHit(5, kStart + 80000);
    aida.AddHit(6, kStart + 107000);
    aida.AddHit(7, kStart + 130000);
    aida.Process();
    assert(aida.implants->size() == 2);
    assert((aida.Times() == Times{80000, 130000}));

    // The implant was read out 20 us after its slow time: the veto covers both times.
    aida.Add(true, 8, kStart + 100000, 5000, true, 20000);
    aida.AddHit(9, kStart + 125000);
    aida.AddHit(10, kStart + 135000);
    aida.Process();
    assert(aida.Times() == Times{135000});

    // So does the time of a decay that was read out late.
    aida.Add(true, 8, kStart + 100000, 5000, true);
    aida.Add(true, 9, kStart + 80000, 1000, false, 20000);
    aida.Add(false, 9, kStart + 80000, 1000);
    aida.Process();
    assert(aida.decays->empty());
}

// HugeThreshold applies to each part of an event with an implant.
void TestHugeThreshold()
{
    Aida aida(10000, 20);
    aida.AddHit(8, kStart + 200000, 5000, true);
    for (int i = 0; i < 30; ++i) aida.AddHit(i, kStart + i * 5000);   // 60 words, but never more than 2 close together
    for (int i = 0; i < 15; ++i) aida.AddHit(i, kStart + 300000 + i); // 30 words at once
    aida.AddHit(40, kStart + 400000);
    aida.Process();
    assert(aida.implants->size() == 1);
    assert(aida.decays->size() == 31 && aida.decays->back().Time == Long64_t(kStart + 400000));
}

// Ordinary events, long ones with implants, noise bursts and pulser events
void PrintRandomEvents(double veto)
{
    Aida aida(veto, 100);
    std::mt19937 random(1);
    const auto pick = [&random](int n) { return int(random() % n); };
    ULong64_t time = kStart;
    std::size_t implants = 0, decays = 0;
    std::cout << std::setprecision(17);
    for (int event = 0; event < 20000; ++event)
    {
        const int kind = pick(10);
        const int hits = kind == 0 ? 60 + pick(80) : kind == 1 ? 0 : pick(12);
        const int length = kind < 5 ? 500000 : 5000;
        for (int i = 0; i < hits; ++i) aida.AddHit(pick(64), time + pick(length), 100 + pick(3000), pick(60) == 0);
        for (int i = 0; kind != 0 && i < pick(30); ++i)
            aida.Add(pick(2), pick(64), time + pick(length), pick(500), false, 2000 * pick(20));
        for (int i = 0; kind == 1 && i < 64; ++i) // 256 channels
            for (int fee = 1; fee <= 4; ++fee)
                aida.words->emplace_back().SetAll(time, time, 0, fee, i, false, 32768 + (fee % 2 ? 900 : -900));
        aida.Process();
        time += 1000000;
        for (const auto* found : {aida.implants, aida.decays})
            for (const auto& hit : *found)
                std::cout << event << ' ' << (found == aida.implants) << ' ' << hit.Time << ' ' << hit.StripX << ' '
                          << hit.StripY << ' ' << hit.EnergyX << ' ' << hit.EnergyY << ' ' << hit.Stopped << '\n';
        implants += aida.implants->size();
        decays += aida.decays->size();
    }
    std::cerr << implants << " implant hits, " << decays << " decay hits\n";
}

// Each configuration needs its own FairRootManager, so its own process.
void Run(const char* name, void (*test)())
{
    std::cout << name << std::endl;
    const auto child = fork();
    assert(child >= 0);
    if (child == 0)
    {
        FairRunAna run;
        test();
        std::cout << std::flush;
        _exit(0);
    }
    int status = 0;
    assert(waitpid(child, &status, 0) == child && status == 0);
}
}

int main(int argc, char** argv)
{
    if (argc == 3 && std::string(argv[1]) == "random")
    {
        FairRunAna run;
        PrintRandomEvents(std::stod(argv[2]));
        return 0;
    }
    Run("Without ImplantVeto", TestWithoutVeto);
    Run("With ImplantVeto", TestVeto);
    Run("HugeThreshold", TestHugeThreshold);
    std::cout << "All passed\n";
}
