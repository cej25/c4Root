#include "IonCorrelations.h"
#include "DecayNoise.h"
#include "IonTable.h"
#include "TargetHistory.h"

#include "AidaHitData.h"
#include "TAidaConfiguration.h"
#include "TCorrelationsConfiguration.h"
#include "BB7FebexHitData.h"
#include "StefanHitData.h"
#include "DegasCalData.h"
#include "FatimaTwinpeaksCalData.h"
#include "TDegasConfiguration.h"
#include "TFatimaTwinpeaksConfiguration.h"
#include "FrsGate.h"
#include "FrsHitData.h"
#include "DegasNearlineSpectra.h"
#include "DegasOnlineSpectra.h"
#include "FatimaNearlineSpectra.h"
#include "FatimaOnlineSpectra.h"
#include "bPlastNearlineSpectra.h"
#include "bPlastOnlineSpectra.h"

#include "FairRootManager.h"
#include "TClonesArray.h"
#include "TDirectory.h"
#include "TFolder.h"
#include "TFile.h"
#include "TH2.h"
#include "TH1.h"
#include "c4Logger.h"

#include <algorithm>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <set>
#include <tuple>
#include <utility>

namespace
{
struct TargetHit
{
    Long64_t time;
    Int_t dssd;
    Int_t minX;
    Int_t maxX;
    Int_t minY;
    Int_t maxY;
    Double_t x;
    Double_t y;
    Double_t positionX;
    Double_t positionY;
    Double_t energy;
    Bool_t stopped;
};

using ReadTarget = std::function<void(std::vector<TargetHit>&)>;

template<class Hit>
ReadTarget BindTarget(FairRootManager& manager, const char* branch)
{
    const auto* hits = manager.InitObjectAs<const std::vector<Hit>*>(branch);
    if (!hits)
    {
        c4LOG(error, "IonCorrelations requires " << branch);
        return {};
    }
    return [hits](std::vector<TargetHit>& output) {
        output.clear();
        for (const auto& hit : *hits)
            output.push_back({hit.Time, hit.DSSD, hit.StripXMin, hit.StripXMax,
                              hit.StripYMin, hit.StripYMax, hit.StripX, hit.StripY, hit.PosX, hit.PosY, hit.Energy, hit.Stopped});
    };
}

bool Passes(FrsGate& gate, const FrsHitItem& hit)
{
    return gate.PassedGate(hit.Get_ID_z41(), hit.Get_ID_z42(), hit.Get_ID_x2(), hit.Get_ID_x4(),
                           hit.Get_ID_AoQ_s2s4(), hit.Get_ID_dEdeg_z41(), hit.Get_sci_e_42());
}

struct StoredImplant
{
    TargetHit hit;
    std::vector<std::size_t> gates;
    std::unique_ptr<IonRow> row; // Only used to save the ion table
};

std::unique_ptr<IonRow> MakeRow(const TargetHit& implant, std::size_t frsHits, const FrsHitItem* ion, std::size_t detectors)
{
    auto row = std::make_unique<IonRow>();
    row->frsHits = frsHits;
    if (ion && frsHits == 1)
    {
        row->z21 = ion->Get_ID_z21();
        row->z41 = ion->Get_ID_z41();
        row->z42 = ion->Get_ID_z42();
        row->aoqS1S2 = ion->Get_ID_AoQ_s1s2();
        row->aoqS2S4 = ion->Get_ID_AoQ_s2s4();
        row->x2 = ion->Get_ID_x2();
        row->x4 = ion->Get_ID_x4();
        row->dEdegZ41 = ion->Get_ID_dEdeg_z41();
        row->sci42E = ion->Get_sci_e_42();
        row->z41Driftcorr = ion->Get_ID_z41_driftcorr();
        row->aoqS2S4Driftcorr = ion->Get_ID_AoQs2s4_driftcorr();
    }
    row->time = implant.time;
    row->dssd = implant.dssd;
    row->x = implant.x;
    row->y = implant.y;
    row->energy = implant.energy;
    row->gammas.resize(detectors);
    return row;
}

using GammaEnergies = std::vector<std::vector<double>>; // One list per gamma detector

struct StoredBeta
{
    TargetHit hit;
    std::shared_ptr<const GammaEnergies> gammas; // Shared by the betas of one event
};

using ReadGammas = std::function<void(std::vector<double>&)>;

template<class Hit, class Energy, class Configuration>
ReadGammas BindGammas(FairRootManager& manager, const char* branch, Energy energy, const Configuration* configuration)
{
    const auto* hits = dynamic_cast<const TClonesArray*>(manager.GetObject(branch));
    if (!hits || hits->GetClass() != Hit::Class())
    {
        c4LOG(error, "IonCorrelations requires " << branch);
        return {};
    }
    return [hits, energy, configuration](std::vector<double>& output) {
        for (Int_t i = 0; i < hits->GetEntriesFast(); ++i)
        {
            const auto* hit = static_cast<const Hit*>(hits->At(i));
            if (hit && !configuration->IsDetectorAuxilliary(hit->Get_detector_id())) output.push_back((hit->*energy)());
        }
    };
}

// The same quantity for betas after and before an implant, and the difference.
struct SubtractedSpectrum
{
    TH1D* after = nullptr;
    TH1D* before = nullptr;
    TH1D* subtracted = nullptr;

    void Fill(double value, bool isAfter) const
    {
        (isAfter ? after : before)->Fill(value);
        subtracted->Fill(value, isAfter ? 1. : -1.);
    }
};

struct BackgroundSpectra
{
    TH1D* signedTime = nullptr;
    TH1D* subtractedTime = nullptr;
    SubtractedSpectrum betaEnergy;
    std::vector<SubtractedSpectrum> gammaEnergies;
};

struct Spectra
{
    std::function<void()> fill;
    std::function<void()> finish;
};

template<class Task>
bool MakeSpectra(std::vector<Spectra>& output, const TString& name)
{
    auto task = std::make_shared<Task>(name);
    task->SetSpectraDirectory(name);
    TDirectory::TContext context(gDirectory);
    if (task->Init() != kSUCCESS) return false;
    output.push_back({[task] { task->FillEvent(); }, [task] { task->FinishTask(); }});
    return true;
}

struct ImplantSpectra
{
    TH1D* energy;
    TH2D* strips;
    TH2D* position;

    void Fill(const TargetHit& hit) const
    {
        energy->Fill(hit.energy);
        strips->Fill(hit.x, hit.y);
        position->Fill(hit.positionX, hit.positionY);
    }
};

struct AidaPlaneSpectra
{
    ImplantSpectra all;
    ImplantSpectra stopped;
};

struct GateOutput
{
    std::vector<Spectra> spectra;
    TH1D* implantEnergy = nullptr;
    std::vector<AidaPlaneSpectra> aidaPlanes;
    TH2D* implantPosition = nullptr;
    TH1D* betaEnergy = nullptr;
    TH1D* implantBetaTime = nullptr;
    BackgroundSpectra background;
};

BackgroundSpectra BookBackground(TDirectory* parent, double window, const std::vector<std::string>& gammas)
{
    auto* directory = parent->mkdir("RandomBackground");
    TDirectory::TContext context(directory);
    const auto book = [directory](const TString& name, const TString& title, int bins, double low, double high) {
        auto* histogram = new TH1D(name, title, bins, low, high);
        histogram->SetDirectory(directory);
        return histogram;
    };
    const auto bookSubtracted = [&book](const TString& stem, const TString& label, int bins, double high) {
        SubtractedSpectrum spectrum;
        spectrum.after = book(stem + "_after", label + ", betas after an implant;Energy;Counts", bins, 0, high);
        spectrum.before = book(stem + "_before", label + ", betas before an implant;Energy;Counts", bins, 0, high);
        spectrum.subtracted = book(stem + "_subtracted", label + ", random background subtracted;Energy;Counts", bins, 0, high);
        spectrum.subtracted->Sumw2();
        return spectrum;
    };

    BackgroundSpectra spectra;
    spectra.signedTime = book("implant_beta_dt_signed", "Beta time minus implant time, all pairs;Time [s];Pairs",
                              1000, -window, window);
    spectra.subtractedTime = book("implant_beta_dt_subtracted", "Implant to beta, random background subtracted;Time [s];Decays",
                                  500, 0, window);
    spectra.subtractedTime->Sumw2();
    spectra.betaEnergy = bookSubtracted("beta_energy", "Decay energy", 2000, 10000);
    for (const auto& detector : gammas)
        spectra.gammaEnergies.push_back(bookSubtracted(detector + "_energy", detector + " energy [keV]", 3000, 3000));
    return spectra;
}
}

struct IonCorrelations::State
{
    const std::vector<FrsHitItem>* frs = nullptr;
    const TAidaConfiguration* aida = nullptr;
    Long64_t frsAidaLower = 0;
    Long64_t frsAidaUpper = 0;
    ULong64_t noFrsMatch = 0;
    ULong64_t ambiguousFrsMatch = 0;
    ReadTarget readImplants;
    ReadTarget readBetas;
    std::vector<TargetHit> implants;
    std::vector<TargetHit> betas;
    std::vector<GateOutput> outputs;
    std::vector<ReadGammas> readGammas;
    TargetHistory<StoredImplant> history;
    TargetHistory<StoredBeta> betaHistory; // Only used when pairs are needed
    bool usePairs = false; // Pair betas with every implant in the window, before and after
    std::unique_ptr<IonTable> table;
    std::unique_ptr<DecayNoise> noise; // Only with a noise cut or its spectra
    TDirectory* noiseDirectory = nullptr;
    Long64_t previousTargetTime = 0;
};

IonCorrelations::IonCorrelations(const char* name, bool online) : FairTask(name), fOnline(online)
{
}

IonCorrelations::~IonCorrelations() = default;

void IonCorrelations::CorrelateImplantBetas(std::chrono::nanoseconds window)
{
    fUseBetas = true;
    fBetaWindow = window;
}

void IonCorrelations::SkipNoisyEvents(std::size_t maximumDecayHits)
{
    fSkipNoisyEvents = true;
    fMaximumDecayHits = maximumDecayHits;
}

void IonCorrelations::SkipNoisyStrips(const std::string& path)
{
    fSkipNoisyStrips = true;
    fNoisyStripPath = path;
}

void IonCorrelations::CorrelateGammas(const std::string& detector)
{
    if (std::find(fGammas.begin(), fGammas.end(), detector) == fGammas.end()) fGammas.push_back(detector);
}

void IonCorrelations::CorrelateGammas(std::initializer_list<std::string> detectors)
{
    for (const auto& detector : detectors) CorrelateGammas(detector);
}

InitStatus IonCorrelations::Init()
{
    auto* manager = FairRootManager::Instance();
    if (!manager) return kFATAL;

    const bool useTarget = fUseImplants || fUseBetas;
    if ((!fRequireFrs && !fGates.empty())
        || (!useTarget && !fTarget.empty()) || (fUseBetas && fBetaWindow.count() <= 0)
        || (fSubtractBackground && !fUseBetas) || (!fTablePath.empty() && !fUseBetas)
        || (!useTarget && fGammas.empty() && !fPlastic))
    {
        c4LOG(error, "IonCorrelations: check the FRS, target, implant-beta window and spectra settings");
        return kFATAL;
    }
    if (!fTablePath.empty() && fOnline)
    {
        c4LOG(error, "IonCorrelations: the ion table can only be saved in a nearline run");
        return kFATAL;
    }
    const bool useNoise = fSkipNoisyEvents || fSkipNoisyStrips || fPlotNoise;
    if ((useNoise && !fUseBetas) || (fSkipNoisyEvents && fMaximumDecayHits == 0))
    {
        c4LOG(error, "IonCorrelations: the noise cuts need CorrelateImplantBetas, and a limit of at least 1 decay hit");
        return kFATAL;
    }
    for (const auto& detector : fGammas)
    {
        if (detector == "DEGAS" || detector == "FATIMA") continue;
        c4LOG(error, "IonCorrelations: unsupported gamma detector " << detector);
        return kFATAL;
    }

    fState = std::make_unique<State>();
    fState->usePairs = fSubtractBackground || !fTablePath.empty();
    if (useNoise)
    {
        fState->noise = std::make_unique<DecayNoise>();
        fState->noise->SetMaximumHits(fMaximumDecayHits);
        const auto problem = fSkipNoisyStrips ? fState->noise->LoadStrips(fNoisyStripPath) : std::string();
        if (!problem.empty())
        {
            c4LOG(error, "IonCorrelations: " << problem);
            return kFATAL;
        }
    }
    if (fRequireFrs)
    {
        fState->frs = manager->InitObjectAs<const std::vector<FrsHitItem>*>("FrsHitData");
        if (!fState->frs)
        {
            c4LOG(error, "IonCorrelations requires FrsHitData");
            return kFATAL;
        }
    }
    if (useTarget)
    {
        if (fTarget == "AIDA")
        {
            if (fRequireFrs)
            {
                const auto gates = TCorrelationsConfiguration::GetInstance()->CorrelationsMap();
                const auto window = gates.find("FRS-AIDA WR Gate");
                if (window == gates.end() || window->second.size() != 2
                    || window->second[0] >= window->second[1])
                {
                    c4LOG(error, "IonCorrelations requires an increasing FRS_AIDA_WR window (ns) in correlations.dat");
                    return kFATAL;
                }
                fState->frsAidaLower = window->second[0];
                fState->frsAidaUpper = window->second[1];
                fState->aida = TAidaConfiguration::GetInstance();
            }
            fState->readImplants = BindTarget<AidaHit>(*manager, "AidaImplantHits");
            if (fUseBetas) fState->readBetas = BindTarget<AidaHit>(*manager, "AidaDecayHits");
        }
        else if (fTarget == "BB7")
        {
            fState->readImplants = BindTarget<BB7FebexHitItem>(*manager, "BB7FebexImplants");
            if (fUseBetas) fState->readBetas = BindTarget<BB7FebexHitItem>(*manager, "BB7FebexDecays");
        }
        else if (fTarget == "STEFAN" && !fUseBetas)
        {
            fState->readImplants = BindTarget<StefanHitItem>(*manager, "StefanHitData");
        }
        else
        {
            c4LOG(error, "IonCorrelations: unsupported target or target mode " << fTarget);
            return kFATAL;
        }
        if (!fState->readImplants || (fUseBetas && !fState->readBetas)) return kFATAL;
    }

    if (fState->usePairs)
    {
        for (const auto& detector : fGammas)
        {
            fState->readGammas.push_back(detector == "DEGAS"
                ? BindGammas<DegasCalData>(*manager, "DegasCalData", &DegasCalData::Get_channel_energy,
                                           TDegasConfiguration::GetInstance())
                : BindGammas<FatimaTwinpeaksCalData>(*manager, "FatimaTwinpeaksCalData", &FatimaTwinpeaksCalData::Get_energy,
                                                     TFatimaTwinpeaksConfiguration::GetInstance()));
            if (!fState->readGammas.back()) return kFATAL;
        }
    }

    std::vector<std::string> names;
    std::set<std::string> uniqueNames;
    for (auto* gate : fGates)
    {
        const auto name = gate ? gate->GetName() : "";
        if (name.empty() || name.find('/') != std::string::npos || !uniqueNames.insert(name).second)
        {
            c4LOG(error, "IonCorrelations requires unique, nonempty ROOT directory names for PID gates");
            return kFATAL;
        }
        names.push_back(name);
    }
    if (names.empty()) names.emplace_back(fRequireFrs ? "AnyFRS" : "NoFRS");

    TFolder* histograms = nullptr;
    if (fOnline)
    {
        histograms = dynamic_cast<TFolder*>(manager->GetObject("Histograms"));
        if (!histograms) return kFATAL;
    }
    // Other tasks can leave gDirectory outside the output file, for example after reading a calibration file.
    TDirectory* outputDirectory = gDirectory;
    if (!fOnline && manager->GetSink() && manager->GetOutFile()) outputDirectory = manager->GetOutFile();
    for (const auto& name : names)
    {
        auto& output = fState->outputs.emplace_back();
        const TString prefix = TString::Format("%s_%s", GetName(), name.c_str());
        if (useTarget)
        {
            TDirectory::TContext context(fOnline ? nullptr : outputDirectory);
            auto* directory = fOnline ? new TDirectory(prefix, prefix, "", 0) : outputDirectory->mkdir(prefix);
            if (!directory) return kFATAL;
            if (histograms) histograms->Add(directory);
            directory->cd();
            output.implantEnergy = new TH1D("implant_energy", "Stopped implant energy;Energy;Implants", 2000, 0, 20000);
            output.implantEnergy->SetDirectory(directory);
            output.implantPosition = new TH2D("implant_strip_xy", "Stopped implant position;X strip;Y strip",
                                                512, -0.5, 511.5, 512, -0.5, 511.5);
            output.implantPosition->SetDirectory(directory);
            if (fState->aida)
            {
                const int xStrips = fState->aida->Wide() ? 386 : 128;
                const double xMax = fState->aida->Wide() ? 113.4 : 37.8;
                for (int dssd = 1; dssd <= fState->aida->DSSDs(); ++dssd)
                {
                    auto* plane = directory->mkdir(Form("DSSD%d", dssd));
                    if (!plane) return kFATAL;
                    TDirectory::TContext planeContext(plane);
                    const auto book = [&](const char* stem, const char* label) {
                        auto* energy = new TH1D(TString::Format("%s_energy", stem),
                                                TString::Format("%s energy;Energy [MeV];Hits", label),
                                                2000, 0, 20000);
                        auto* strips = new TH2D(TString::Format("%s_strip_xy", stem),
                                                TString::Format("%s hit pattern;X strip;Y strip", label),
                                                xStrips, 0, xStrips, 128, 0, 128);
                        auto* position = new TH2D(TString::Format("%s_pos_xy", stem),
                                                  TString::Format("%s position;X [mm];Y [mm]", label),
                                                  xStrips, -xMax, xMax, 128, -37.8, 37.8);
                        energy->SetDirectory(plane);
                        strips->SetDirectory(plane);
                        position->SetDirectory(plane);
                        return ImplantSpectra{energy, strips, position};
                    };
                    output.aidaPlanes.push_back({
                        book("target_hit", "Target Stack hit"),
                        book("implant", "Stopped implant")
                    });
                }
            }
            if (fUseBetas)
            {
                output.betaEnergy = new TH1D("beta_energy", "Matched decay energy;Energy;Decays", 2000, 0, 10000);
                output.betaEnergy->SetDirectory(directory);
                output.implantBetaTime = new TH1D("implant_beta_dt", "Implant to beta;Time [s];Decays",
                                                  500, 0, fBetaWindow.count() / 1e9);
                output.implantBetaTime->SetDirectory(directory);
                if (fSubtractBackground)
                    output.background = BookBackground(directory, fBetaWindow.count() / 1e9, fGammas);
            }
        }
        for (const auto& detector : fGammas)
        {
            const TString directory = prefix + "_" + detector.c_str();
            const bool ok = detector == "DEGAS"
                ? (fOnline ? MakeSpectra<DegasOnlineSpectra>(output.spectra, directory)
                           : MakeSpectra<DegasNearlineSpectra>(output.spectra, directory))
                : (fOnline ? MakeSpectra<FatimaOnlineSpectra>(output.spectra, directory)
                           : MakeSpectra<FatimaNearlineSpectra>(output.spectra, directory));
            if (!ok) return kFATAL;
        }
        if (fPlastic && !(fOnline ? MakeSpectra<bPlastOnlineSpectra>(output.spectra, prefix + "_bPlast")
                                  : MakeSpectra<bPlastNearlineSpectra>(output.spectra, prefix + "_bPlast")))
            return kFATAL;
    }
    if (fState->noise)
    {
        TDirectory::TContext context(fOnline ? nullptr : outputDirectory);
        const TString name = TString::Format("%s_DecayNoise", GetName());
        fState->noiseDirectory = fOnline ? new TDirectory(name, name, "", 0) : outputDirectory->mkdir(name);
        if (!fState->noiseDirectory) return kFATAL;
        if (histograms) histograms->Add(fState->noiseDirectory);
        const auto eventGap = fTarget == "AIDA" ? TAidaConfiguration::GetInstance()->EventWindow() : 0;
        fState->noise->Book(fState->noiseDirectory, fBetaWindow.count(), eventGap);
    }
    if (!fTablePath.empty())
    {
        fState->table = IonTable::Create(fTablePath, fBetaWindow.count() / 1e9, fGammas);
        if (!fState->table)
        {
            c4LOG(error, "IonCorrelations cannot write the ion table " << fTablePath);
            return kFATAL;
        }
    }
    return kSUCCESS;
}

void IonCorrelations::Exec(Option_t*)
{
    auto& state = *fState;
    std::vector<std::size_t> eventGates;
    if (!state.aida)
    {
        if (!state.frs || (!state.frs->empty() && fGates.empty())) eventGates.push_back(0);
        for (std::size_t i = 0; i < fGates.size(); ++i)
        {
            if (std::any_of(state.frs->begin(), state.frs->end(),
                            [gate = fGates[i]](const auto& hit) { return Passes(*gate, hit); }))
                eventGates.push_back(i);
        }
    }

    const Long64_t window = fBetaWindow.count();
    // Also rejects corrupt times so large that adding the window would overflow.
    const auto validTime = [window](Long64_t time) {
        return time > 0 && time <= std::numeric_limits<Long64_t>::max() - window;
    };
    Long64_t targetTime = 0; // Latest implant or beta in this event

    // An implant and all the hits of one beta event count as one pair for the gammas.
    std::set<std::tuple<const StoredImplant*, const GammaEnergies*, bool>> gammaPairs;
    const auto fillPair = [&](StoredImplant& implant, const StoredBeta& beta, bool isLatest) {
        const auto difference = beta.hit.time - implant.hit.time;
        if (difference == 0 || (implant.gates.empty() && !implant.row)) return;
        const bool isAfter = difference > 0;
        const double seconds = difference / 1e9;
        const bool fillGammas = gammaPairs.emplace(&implant, beta.gammas.get(), isAfter).second;
        if (implant.row)
        {
            auto& row = *implant.row;
            row.betaTime.push_back(seconds);
            row.betaEnergy.push_back(beta.hit.energy);
            row.betaLatest.push_back(isLatest);
            for (std::size_t detector = 0; fillGammas && detector < beta.gammas->size(); ++detector)
                for (const auto energy : (*beta.gammas)[detector])
                {
                    row.gammas[detector].energy.push_back(energy);
                    row.gammas[detector].time.push_back(seconds);
                    row.gammas[detector].beta.push_back(row.betaTime.size() - 1);
                }
        }
        if (!fSubtractBackground) return;
        for (const auto i : implant.gates)
        {
            const auto& background = state.outputs[i].background;
            background.signedTime->Fill(seconds);
            background.subtractedTime->Fill(isAfter ? seconds : -seconds, isAfter ? 1. : -1.);
            background.betaEnergy.Fill(beta.hit.energy, isAfter);
            if (!fillGammas) continue;
            for (std::size_t detector = 0; detector < beta.gammas->size(); ++detector)
                for (const auto energy : (*beta.gammas)[detector]) background.gammaEnergies[detector].Fill(energy, isAfter);
        }
    };

    std::vector<bool> fill(state.outputs.size(), false);
    if (state.readImplants)
    {
        state.readImplants(state.implants);
        for (const auto& implant : state.implants)
        {
            if (!validTime(implant.time) || (!implant.stopped && !state.aida)) continue;
            if (implant.stopped) targetTime = std::max(targetTime, implant.time);
            if (implant.stopped && state.noise) state.noise->CountImplant(implant);
            const auto* selected = &eventGates;
            std::vector<std::size_t> implantGates;
            const FrsHitItem* ion = nullptr;
            std::size_t frsHits = 0;
            if (!state.aida && state.frs)
            {
                frsHits = state.frs->size();
                if (frsHits > 0) ion = &state.frs->front();
            }
            if (state.aida)
            {
                const auto inTime = [&](const FrsHitItem& hit) {
                    const auto time = hit.Get_wr_t();
                    if (time <= 0) return false;
                    const auto difference = implant.time - time;
                    return state.frsAidaLower < difference && difference < state.frsAidaUpper;
                };
                const auto end = state.frs->end();
                const auto match = std::find_if(state.frs->begin(), end, inTime);
                frsHits = std::count_if(match, end, inTime);
                if (frsHits > 0) ion = &*match;
                if (frsHits == 0)
                {
                    if (implant.stopped) ++state.noFrsMatch;
                }
                else if (frsHits > 1)
                {
                    if (implant.stopped) ++state.ambiguousFrsMatch;
                }
                else if (fGates.empty()) implantGates.push_back(0);
                else
                {
                    for (std::size_t i = 0; i < fGates.size(); ++i)
                        if (Passes(*fGates[i], *ion)) implantGates.push_back(i);
                }
                selected = &implantGates;
            }
            for (const auto i : *selected)
            {
                auto& output = state.outputs[i];
                const auto& planes = output.aidaPlanes;
                if (implant.dssd > 0 && static_cast<std::size_t>(implant.dssd) <= planes.size())
                {
                    const auto& plane = planes[implant.dssd - 1];
                    plane.all.Fill(implant);
                    if (implant.stopped) plane.stopped.Fill(implant);
                }
                if (!implant.stopped) continue;
                output.implantEnergy->Fill(implant.energy);
                output.implantPosition->Fill(implant.x, implant.y);
                if (!fUseBetas) fill[i] = true;
            }
            if (fUseBetas && implant.stopped)
            {
                auto& stored = state.history.Add(StoredImplant{implant, *selected,
                    state.table ? MakeRow(implant, frsHits, ion, fGammas.size()) : nullptr});
                if (!state.usePairs || (selected->empty() && !state.table)) continue;
                for (const auto* beta : state.betaHistory.Matching(implant, implant.time - window, implant.time + window))
                    fillPair(stored, *beta, false);
            }
        }
    }
    else
    {
        for (const auto i : eventGates) fill[i] = true;
    }

    if (state.readBetas)
    {
        state.readBetas(state.betas);
        if (state.noise) state.noise->Clean(state.betas);
        std::shared_ptr<GammaEnergies> gammas;
        if (state.usePairs && !state.betas.empty())
        {
            gammas = std::make_shared<GammaEnergies>(state.readGammas.size());
            for (std::size_t i = 0; i < gammas->size(); ++i) state.readGammas[i]((*gammas)[i]);
        }
        for (const auto& beta : state.betas)
        {
            if (!validTime(beta.time)) continue;
            targetTime = std::max(targetTime, beta.time);
            const auto* latest = state.history.Latest(beta, beta.time - window);
            if (latest)
            {
                for (const auto i : latest->gates)
                {
                    state.outputs[i].betaEnergy->Fill(beta.energy);
                    state.outputs[i].implantBetaTime->Fill((beta.time - latest->hit.time) / 1e9);
                    fill[i] = true;
                }
            }
            if (state.usePairs)
            {
                const auto& stored = state.betaHistory.Add(StoredBeta{beta, gammas});
                for (auto* implant : state.history.Matching(beta, beta.time - window, beta.time + window))
                    fillPair(*implant, stored, implant == latest);
            }
        }
        if (targetTime > 0)
        {
            // Keep everything that either this event or the previous one can still use. One event
            // with a corrupt time then cannot empty the history.
            const auto [older, newer] = std::minmax(targetTime, state.previousTargetTime);
            state.history.Prune(older - window, newer + window, [&state](StoredImplant& implant) {
                if (implant.row) state.table->Fill(*implant.row); // Its window has passed
            });
            state.betaHistory.Prune(older - window, newer + window, [](const StoredBeta&) {});
            state.previousTargetTime = targetTime;
        }
    }

    for (std::size_t i = 0; i < fill.size(); ++i)
        if (fill[i])
            for (const auto& spectra : state.outputs[i].spectra) spectra.fill();
}

void IonCorrelations::FinishTask()
{
    if (!fState) return;
    if (fState->table)
    {
        fState->history.Clear([this](StoredImplant& implant) {
            if (implant.row) fState->table->Fill(*implant.row);
        });
        if (fState->table->Close()) c4LOG(info, "Saved the ion table " << fTablePath);
        else c4LOG(error, "The ion table " << fTablePath << " is incomplete: writing to it failed");
        fState->table.reset();
    }
    if (fState->aida)
        c4LOG(info, "Stopped AIDA implants without an in-window FRS hit: " << fState->noFrsMatch
                     << ", with multiple in-window FRS hits: " << fState->ambiguousFrsMatch);
    if (fState->noise)
    {
        fState->noise->Finish();
        c4LOG(info, GetName() << " skipped " << fState->noise->Summary());
    }
    // Live runs may have no output sink, and GetOutFile() crashes without one.
    auto* manager = FairRootManager::Instance();
    auto* file = manager->GetSink() ? manager->GetOutFile() : nullptr;
    if (!fOnline && file && fState->noiseDirectory)
    {
        TDirectory::TContext context(file);
        fState->noiseDirectory->Write();
    }
    for (const auto& output : fState->outputs)
    {
        for (const auto& spectra : output.spectra)
            if (fOnline || file) spectra.finish();
        if (!fOnline && file && output.implantEnergy)
        {
            TDirectory::TContext context(file);
            output.implantEnergy->GetDirectory()->Write();
        }
    }
}

ClassImp(IonCorrelations)
