// Apply ion gates to tables saved with IonCorrelations::SaveIonTable, without the raw data.
//
//   root -l -b -q 'gate_ion_table.C("ions_*.root", "166Tb.root,162Eu.root", "gated.root")'
//
// tables: one file, or several with wildcards. gates: FrsGate files, separated by commas.
// Each gate gets a folder with the histograms IonCorrelations makes, with the same names and bins.
// For an online run that is still going, use live_ion_gates.C.
// See documentation/ION_CORRELATIONS.md.

#ifndef GATE_ION_TABLE_C // Also included by live_ion_gates.C
#define GATE_ION_TABLE_C

#include <algorithm>
#include <functional>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <vector>

// The same quantity for betas after and before an ion, and the difference.
struct SubtractedHistogram
{
    TH1D* after;
    TH1D* before;
    TH1D* subtracted;

    SubtractedHistogram(const TString& stem, const TString& label, int bins, double high)
    {
        after = new TH1D(stem + "_after", label + ", betas after an implant;Energy;Counts", bins, 0, high);
        before = new TH1D(stem + "_before", label + ", betas before an implant;Energy;Counts", bins, 0, high);
        subtracted = new TH1D(stem + "_subtracted", label + ", random background subtracted;Energy;Counts", bins, 0, high);
        subtracted->Sumw2();
    }

    void Fill(double value, bool isAfter)
    {
        (isAfter ? after : before)->Fill(value);
        subtracted->Fill(value, isAfter ? 1. : -1.);
    }
};

struct GateHistograms
{
    std::unique_ptr<FrsGate> gate;
    Long64_t ions = 0;
    TH1D *implantEnergy, *betaEnergy, *implantBetaTime, *signedTime, *subtractedTime;
    TH1D *openImplants = nullptr, *decaysPerImplant = nullptr; // Only for tables made between spills
    TH2D* implantPosition;
    std::unique_ptr<SubtractedHistogram> subtractedBeta;
    std::vector<SubtractedHistogram> gammas;

    void Book(TDirectory* output, double window, const std::vector<std::string>& detectors, bool betweenSpills)
    {
        auto* directory = output->mkdir(gate->GetName().c_str());
        directory->cd();
        implantEnergy = new TH1D("implant_energy", "Stopped implant energy;Energy;Implants", 2000, 0, 20000);
        implantPosition = new TH2D("implant_strip_xy", "Stopped implant position;X strip;Y strip",
                                   512, -0.5, 511.5, 512, -0.5, 511.5);
        betaEnergy = new TH1D("beta_energy", "Matched decay energy;Energy;Decays", 2000, 0, 10000);
        implantBetaTime = new TH1D("implant_beta_dt", "Implant to beta;Time [s];Decays", 500, 0, window);
        directory->mkdir("RandomBackground")->cd();
        signedTime = new TH1D("implant_beta_dt_signed", "Beta time minus implant time, all pairs;Time [s];Pairs",
                              1000, -window, window);
        subtractedTime = new TH1D("implant_beta_dt_subtracted",
                                  "Implant to beta, random background subtracted;Time [s];Decays", 500, 0, window);
        subtractedTime->Sumw2();
        if (betweenSpills)
        {
            openImplants = new TH1D("open_implants", "Implants for which this time counts, before and after;Time [s];Implants",
                                    500, 0, window);
            decaysPerImplant = new TH1D("decays_per_implant", "Random background subtracted, divided by open_implants;"
                                        "Time [s];Decays per implant", 500, 0, window);
        }
        subtractedBeta = std::make_unique<SubtractedHistogram>("beta_energy", "Decay energy", 2000, 10000);
        for (const auto& detector : detectors)
            gammas.emplace_back(detector + "_energy", detector + " energy [keV]", 3000, 3000);
    }

    // Each bin gets the part of it that is open for this ion.
    void AddOpenTime(double from, double to)
    {
        const auto& axis = *openImplants->GetXaxis();
        const int last = std::min(axis.FindFixBin(to), axis.GetNbins());
        for (int bin = axis.FindFixBin(from); bin <= last; ++bin)
        {
            const double part = std::min(to, axis.GetBinUpEdge(bin)) - std::max(from, axis.GetBinLowEdge(bin));
            if (part > 0) openImplants->AddBinContent(bin, part / axis.GetBinWidth(bin));
        }
    }

    // Leaves out the bins that are open for less than a tenth of the ions.
    void DivideByOpenImplants()
    {
        openImplants->SetEntries(ions);
        for (int bin = 1; bin <= decaysPerImplant->GetNbinsX(); ++bin)
        {
            const double open = openImplants->GetBinContent(bin);
            decaysPerImplant->SetBinContent(bin, open > 0.1 * ions ? subtractedTime->GetBinContent(bin) / open : 0);
            decaysPerImplant->SetBinError(bin, open > 0.1 * ions ? subtractedTime->GetBinError(bin) / open : 0);
        }
        decaysPerImplant->SetEntries(subtractedTime->GetEntries());
    }
};

// The gate in a file, named after the file. Null, with a message, if it cannot be used.
std::unique_ptr<FrsGate> OpenIonGate(const TString& file)
{
    TString name = gSystem->BaseName(file);
    if (name.EndsWith(".root")) name.Resize(name.Length() - 5);
    std::unique_ptr<FrsGate> gate;
    try
    {
        gate = std::make_unique<FrsGate>(name.Data(), file.Data());
    }
    catch (const std::runtime_error& error)
    {
        std::cerr << error.what() << "\n";
        return nullptr;
    }
    // These are the cuts that FrsGate::PassedGate looks at.
    if (gate->cut_Z41_AoQs2s4 || gate->cut_Z41_Z42 || gate->cut_x2_AoQs2s4 || gate->cut_x4_AoQs2s4
        || gate->cut_dEdegZ41_Z41 || gate->cut_sci42E_Z41)
        return gate;
    std::cerr << file << " has no cut that c4Root looks for, so every ion would pass. "
              << "A Z against A/Q cut must be named cut_Z41_AoQs2s4\n";
    return nullptr;
}

std::vector<std::string> GammaDetectors(TTree& ions)
{
    std::vector<std::string> detectors;
    for (const std::string detector : {"DEGAS", "FATIMA"})
    {
        TString stem = detector.c_str();
        stem.ToLower();
        if (ions.GetBranch(stem + "_energy")) detectors.push_back(detector);
    }
    return detectors;
}

// Adds the ions to the histograms of every gate. Returns the number of ions without exactly one FRS hit, or -1 if
// the tables cannot be read to the end. idle is called now and then, and stops the reading if it returns false.
Long64_t FillIonGates(TChain& ions, const std::vector<GateHistograms*>& outputs, const std::vector<std::string>& detectors,
                      bool betweenSpills, const std::function<bool()>& idle = {})
{
    TTreeReader reader(&ions);
    TTreeReaderValue<Int_t> frsHits(reader, "frs_hits");
    TTreeReaderValue<Float_t> z41(reader, "z41"), z42(reader, "z42"), x2(reader, "x2"), x4(reader, "x4"),
        aoq(reader, "aoq_s2s4"), dEdeg(reader, "dEdeg_z41"), sci42E(reader, "sci42E");
    TTreeReaderValue<Double_t> x(reader, "x"), y(reader, "y"), energy(reader, "energy");
    TTreeReaderValue<std::vector<Double_t>> betaTime(reader, "beta_dt"), betaEnergy(reader, "beta_energy");
    TTreeReaderValue<std::vector<Int_t>> betaLatest(reader, "beta_latest");
    std::unique_ptr<TTreeReaderValue<std::vector<Double_t>>> openFrom, openTo;
    if (betweenSpills)
    {
        openFrom = std::make_unique<TTreeReaderValue<std::vector<Double_t>>>(reader, "open_from");
        openTo = std::make_unique<TTreeReaderValue<std::vector<Double_t>>>(reader, "open_to");
    }
    std::vector<std::unique_ptr<TTreeReaderValue<std::vector<Double_t>>>> gammaEnergy, gammaTime;
    for (const auto& detector : detectors)
    {
        TString stem = detector.c_str();
        stem.ToLower();
        gammaEnergy.push_back(std::make_unique<TTreeReaderValue<std::vector<Double_t>>>(reader, stem + "_energy"));
        gammaTime.push_back(std::make_unique<TTreeReaderValue<std::vector<Double_t>>>(reader, stem + "_dt"));
    }

    Long64_t unidentified = 0;
    Long64_t count = 0;
    while (reader.Next())
    {
        if (idle && ++count % 1000 == 0 && !idle()) return -1;
        if (*frsHits != 1)
        {
            ++unidentified;
            continue;
        }
        for (auto* result : outputs)
        {
            if (!result->gate->PassedGate(*z41, *z42, *x2, *x4, *aoq, *dEdeg, *sci42E)) continue;
            ++result->ions;
            result->implantEnergy->Fill(*energy);
            result->implantPosition->Fill(*x, *y);
            if (betweenSpills)
                for (std::size_t i = 0; i < (*openFrom)->size(); ++i) result->AddOpenTime((**openFrom)[i], (**openTo)[i]);
            for (std::size_t i = 0; i < betaTime->size(); ++i)
            {
                const double time = (*betaTime)[i];
                const bool isAfter = time > 0;
                if ((*betaLatest)[i])
                {
                    result->betaEnergy->Fill((*betaEnergy)[i]);
                    result->implantBetaTime->Fill(time);
                }
                result->signedTime->Fill(time);
                result->subtractedTime->Fill(std::abs(time), isAfter ? 1. : -1.);
                result->subtractedBeta->Fill((*betaEnergy)[i], isAfter);
            }
            for (std::size_t detector = 0; detector < detectors.size(); ++detector)
            {
                const auto& energies = **gammaEnergy[detector];
                const auto& times = **gammaTime[detector];
                for (std::size_t i = 0; i < energies.size(); ++i)
                    result->gammas[detector].Fill(energies[i], times[i] > 0);
            }
        }
    }
    return reader.GetEntryStatus() == TTreeReader::kEntryBeyondEnd ? unidentified : -1;
}

bool gate_ion_table(const char* tables, const char* gates, const char* outputFile = "gated_ions.root")
{
    TChain ions("Ions");
    if (ions.Add(tables) == 0 || ions.GetEntries() == 0)
    {
        std::cerr << "No ions found in " << tables << "\n";
        return false;
    }

    std::vector<GateHistograms> outputs;
    std::set<std::string> names;
    std::unique_ptr<TObjArray> files(TString(gates).Tokenize(", "));
    for (auto* entry : *files)
    {
        const TString file = entry->GetName();
        if (gSystem->AccessPathName(file) || !names.insert(gSystem->BaseName(file)).second)
        {
            std::cerr << "Gate file " << file << " is missing, or its name is used twice\n";
            return false;
        }
        auto gate = OpenIonGate(file);
        if (!gate) return false;
        outputs.emplace_back().gate = std::move(gate);
    }
    if (outputs.empty())
    {
        std::cerr << "Give at least one gate file\n";
        return false;
    }

    // Tables from runs with different windows cannot be added up.
    const double window = ions.GetMaximum("window");
    if (ions.GetMinimum("window") != window)
    {
        std::cerr << "These tables were saved with different implant-beta windows\n";
        return false;
    }

    // Nor can tables with all the decays and tables with only those between spills.
    const bool betweenSpills = ions.GetBranch("open_from");
    for (Long64_t i = 0; i < ions.GetNtrees(); ++i)
    {
        if (ions.GetTreeOffset()[i] >= ions.GetEntries()) break; // Empty tables at the end
        ions.LoadTree(ions.GetTreeOffset()[i]);
        if (betweenSpills == static_cast<bool>(ions.GetTree()->GetBranch("open_from"))) continue;
        std::cerr << "Only some of these tables were saved with UseDecaysBetweenSpills\n";
        return false;
    }

    const auto detectors = GammaDetectors(ions);
    for (auto* file : *ions.GetListOfFiles())
        if (gSystem->UnixPathName(file->GetTitle()) == TString(outputFile))
        {
            std::cerr << outputFile << " is one of the tables. Choose another output file\n";
            return false;
        }
    std::unique_ptr<TFile> output(TFile::Open(outputFile, "RECREATE"));
    if (!output || output->IsZombie()) return false;
    for (auto& result : outputs) result.Book(output.get(), window, detectors, betweenSpills);

    std::vector<GateHistograms*> gated;
    for (auto& result : outputs) gated.push_back(&result);
    const auto unidentified = FillIonGates(ions, gated, detectors, betweenSpills);
    if (unidentified < 0)
    {
        std::cerr << "Stopped before the end of " << tables << ": the files do not match or one is damaged\n";
        return false;
    }

    if (betweenSpills)
        for (auto& result : outputs) result.DivideByOpenImplants();
    std::cout << ions.GetEntries() << " ions, " << unidentified << " without exactly one FRS hit\n";
    for (const auto& result : outputs) std::cout << result.gate->GetName() << ": " << result.ions << " ions\n";
    output->Write();
    std::cout << "Saved " << outputFile << "\n";
    return true;
}

#endif
