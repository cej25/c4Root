// Draw gates on FRS ions and save them as FrsGate files, one file per ion.
//
//   root -l run_0001.root macros/util/draw_frs_gate.C
//
// Without a data file it prints full instructions:  root -l macros/util/draw_frs_gate.C
// While it runs, type ? at any question to see them.
//
// The script asks for the ion, for example 166Tb, zooms in on where it should be and saves 166Tb.root here.
// Give it a file with the evt tree, an ion table (IonCorrelations::SaveIonTable) or a file with the FRS histograms.
// Several trees or ion tables are added up. Files can also be an argument, with wildcards:
//
//   root -l 'macros/util/draw_frs_gate.C("run_*.root", "mhtdc corr")'
//
// options: "tac" or "mhtdc" to choose the identification (default: TAC if the file has it),
//          "corr" to use the angle-corrected A/Q.
// See documentation/FRS_GATES.md.

#include <Buttons.h>
#include <TCreatePrimitives.h>

#include <poll.h>
#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace frs_gate_drawing
{
enum Quantity { kAoQ, kZ41, kZ42, kX2, kX4, kDEdeg, kSci42E, kQuantities };

const char* const kLabels[kQuantities] = {"A/Q (S2-S4)", "Z41", "Z42", "x at S2 [mm]", "x at S4 [mm]",
                                          "Energy loss in S2 degrader", "Energy in SC42"};

// The cuts that FrsGate::PassedGate looks at, with the axes that it expects.
struct CutKind
{
    const char* name;
    const char* label;
    Quantity x, y;
    const char* histogram;
    bool histogramSwapped; // This histogram has x and y the other way round
};

const std::vector<CutKind> kCuts = {
    {"cut_Z41_AoQs2s4", "Z41 against A/Q", kAoQ, kZ41, "h2_Z41_vs_AoQs2s4", false},
    {"cut_Z41_Z42", "Z41 against Z42", kZ42, kZ41, "h2_Z41_vs_Z42", true},
    {"cut_x2_AoQs2s4", "x at S2 against A/Q", kAoQ, kX2, "h2_x2_vs_AoQs2s4", false},
    {"cut_x4_AoQs2s4", "x at S4 against A/Q", kAoQ, kX4, "h2_x4_vs_AoQs2s4", false},
    {"cut_dEdeg_Z41", "Z41 against energy loss in the S2 degrader", kDEdeg, kZ41, "h2_dEdegZ41_vs_Z41", true},
    {"cut_sci42E_Z41", "Z41 against energy in SC42", kSci42E, kZ41, "h2_SC42dE_vs_Z41", true}};

bool inputEnded = false;

void PrintInstructions()
{
    std::cout << R"(
==================== HOW TO DRAW AN FRS GATE ====================

START
  Load the c4Root environment (config.sh), go to the folder where
  the gate should be saved, and give this script your data file:

    root -l run_0001.root /path/to/c4Root/macros/util/draw_frs_gate.C

  The file can hold the evt tree, an ion table, or FRS histograms.

STEPS
  1. In the terminal, type the ion, for example 166Tb, and press Enter.
     A plot opens. A red cross marks where the ion should be, if the
     calibration is right and the ion is fully stripped.
     Any other name, such as allTb, shows the whole plot.
  2. In the plot, click point by point around the ion.
     DOUBLE-CLICK the last point to close the cut.
     You do not need to choose a tool first.
  3. In the terminal, read how many ions are inside. Then type:
       Enter   save the cut
       r       draw it again
       w       show the whole plot, zoom if you want, and draw again
       s       skip this cut without saving
     Before you save, you can still drag the points with the mouse.
  4. Type a number to add another cut to the same ion, for example
     Z41 against Z42. An ion must be inside ALL cuts to pass.
     One cut is enough. Press Enter when the gate is finished.
  5. Type the next ion, or press Enter to stop.

RESULT
  One file per ion, for example 166Tb.root, in the folder you started
  from. The script prints the lines to copy into your run macro.
  To change a gate, start in the same folder and type its name again.

ZOOM
  Drag along an axis when the script says you can zoom.

OPTIONS
  Several files:     root -l 'draw_frs_gate.C("run_*.root")'
  Multi-hit TDC:     root -l 'draw_frs_gate.C("run_0001.root", "mhtdc")'
  Corrected A/Q:     root -l 'draw_frs_gate.C("run_0001.root", "corr")'
  Both:              root -l 'draw_frs_gate.C("run_0001.root", "mhtdc corr")'
  Give the full path of draw_frs_gate.C if it is in another folder.

IF SOMETHING GOES WRONG
  No plot opens:     do not use root -b. Over ssh, connect with ssh -Y.
  Cut looks wrong:   type r and draw it again.
  Want to give up:   press Enter in the terminal. Nothing is saved for
                     a cut that is not closed.

More: documentation/FRS_GATES.md
=================================================================

)" << std::flush;
}

// Read a line while the plot stays alive, so that it can be zoomed and the cut can be moved.
std::string ReadLine(const std::string& question)
{
    std::cout << question << std::flush;
    std::string answer;
    while (!inputEnded)
    {
        pollfd input{STDIN_FILENO, POLLIN, 0};
        if (poll(&input, 1, 20) <= 0)
        {
            gSystem->ProcessEvents();
            continue;
        }
        char character;
        if (read(STDIN_FILENO, &character, 1) != 1) inputEnded = true;
        else if (character == '\n') break;
        else answer += character;
    }
    const auto first = answer.find_first_not_of(" \t\r");
    if (first == std::string::npos) return "";
    return answer.substr(first, answer.find_last_not_of(" \t\r") - first + 1);
}

std::string Ask(const std::string& question)
{
    std::string answer;
    while ((answer = ReadLine(question)) == "?" || answer == "help") PrintInstructions();
    return answer;
}

// Z and A from a name such as 166Tb, Tb166 or 166Tb_new.
bool ParseIon(const TString& name, int& z, int& a)
{
    static const TString symbols =
        " H He Li Be B C N O F Ne Na Mg Al Si P S Cl Ar K Ca Sc Ti V Cr Mn Fe Co Ni Cu Zn Ga Ge As Se Br Kr Rb Sr Y Zr"
        " Nb Mo Tc Ru Rh Pd Ag Cd In Sn Sb Te I Xe Cs Ba La Ce Pr Nd Pm Sm Eu Gd Tb Dy Ho Er Tm Yb Lu Hf Ta W Re Os Ir"
        " Pt Au Hg Tl Pb Bi Po At Rn Fr Ra Ac Th Pa U Np Pu Am Cm Bk Cf ";
    TString text = name;
    TPRegexp massFirst("^([0-9]+)([A-Z][a-z]?)([^A-Za-z].*)?$"), symbolFirst("^([A-Z][a-z]?)([0-9]+)([^0-9].*)?$");
    TString symbol;
    std::unique_ptr<TObjArray> parts(massFirst.MatchS(text));
    if (parts->GetEntriesFast() >= 3)
    {
        a = TString(parts->At(1)->GetName()).Atoi();
        symbol = parts->At(2)->GetName();
    }
    else
    {
        parts.reset(symbolFirst.MatchS(text));
        if (parts->GetEntriesFast() < 3) return false;
        symbol = parts->At(1)->GetName();
        a = TString(parts->At(2)->GetName()).Atoi();
    }
    const auto position = symbols.Index(" " + symbol + " ");
    if (position < 0) return false;
    z = TString(symbols(0, position + 1)).CountChar(' ');
    return a >= z && a <= 4 * z;
}

// The ions of a file, or its histograms.
class Source
{
public:
    std::vector<std::vector<double>> ions; // [quantity][ion]
    TString expressions[kQuantities];
    bool fromTree = false;

    bool Open(const std::vector<TString>& files, TString options)
    {
        options.ToLower();
        fCorrected = options.Contains("corr");
        const bool onlyTac = options.Contains("tac"), onlyMhtdc = options.Contains("mhtdc");

        TChain table("Ions"), events("evt");
        for (const auto& file : files)
        {
            table.Add(file);
            events.Add(file);
        }
        // Files of the other type have no such tree. That is not an error here.
        const int level = gErrorIgnoreLevel;
        gErrorIgnoreLevel = kFatal;
        const Long64_t tableEntries = table.GetEntries(), eventEntries = events.GetEntries();
        const bool hasHits = eventEntries > 0 && events.GetBranch("FrsHitData");
        const bool hasMultiHits = eventEntries > 0 && events.GetBranch("FrsMultiHitData");
        gErrorIgnoreLevel = level;

        if (tableEntries > 0)
        {
            if (fCorrected || onlyMhtdc)
            {
                std::cerr << "An ion table holds only the TAC identification without the A/Q correction\n";
                return false;
            }
            const char* names[] = {"aoq_s2s4", "z41", "z42", "x2", "x4", "dEdeg_z41", "sci42E"};
            std::copy(names, names + kQuantities, expressions);
            return Read(table, "frs_hits==1", "the ion table");
        }
        if (!onlyMhtdc)
        {
            SetTacNames();
            if (hasHits && Read(events, "", "the TAC identification")) return true;
            if (FindHistograms(files, "")) return true;
        }
        if (!onlyTac)
        {
            SetMhtdcNames();
            if (hasMultiHits && Read(events, "", "the multi-hit TDC identification")) return true;
            if (FindHistograms(files, "_mhtdc")) return true;
        }
        std::cerr << "No identified FRS ions in the tree, and no filled FRS histogram such as h2_Z41_vs_AoQs2s4\n";
        return false;
    }

    // A histogram with the axes of the cut. Null if the file does not have it.
    std::unique_ptr<TH2> Histogram(const CutKind& kind) const
    {
        const auto found = fHistograms.find(kind.name);
        if (found == fHistograms.end()) return nullptr;
        const TH2& saved = *found->second;
        const TAxis& x = *(kind.histogramSwapped ? saved.GetYaxis() : saved.GetXaxis());
        const TAxis& y = *(kind.histogramSwapped ? saved.GetXaxis() : saved.GetYaxis());
        auto plot = std::make_unique<TH2D>("frs_gate_plot", "", x.GetNbins(), x.GetXmin(), x.GetXmax(),
                                          y.GetNbins(), y.GetXmin(), y.GetXmax());
        plot->SetDirectory(nullptr);
        for (int i = 1; i <= x.GetNbins(); ++i)
            for (int j = 1; j <= y.GetNbins(); ++j)
                plot->SetBinContent(i, j, kind.histogramSwapped ? saved.GetBinContent(j, i) : saved.GetBinContent(i, j));
        return plot;
    }

    bool Has(const CutKind& kind) const
    {
        if (!fromTree) return fHistograms.count(kind.name);
        const auto filled = [this](Quantity quantity) {
            return std::any_of(ions[quantity].begin(), ions[quantity].end(),
                               [](double value) { return std::isfinite(value) && value != 0 && value > -900; });
        };
        return filled(kind.x) && filled(kind.y);
    }

private:
    bool fCorrected = false;
    std::map<std::string, std::unique_ptr<TH2>> fHistograms;

    void SetTacNames()
    {
        const char* names[] = {fCorrected ? "fID_AoQ_corr_s2s4" : "fID_AoQ_s2s4", "fID_z41", "fID_z42", "fID_x2",
                               "fID_x4", "fID_dEdeg_z41", "fsci_e_42"};
        for (int i = 0; i < kQuantities; ++i) expressions[i] = TString("FrsHitData.") + names[i];
    }

    void SetMhtdcNames()
    {
        const char* names[] = {fCorrected ? "fID_AoQ_corr_s2s4_mhtdc" : "fID_AoQ_s2s4_mhtdc", "fID_z41_mhtdc",
                               "fID_z42_mhtdc", "fID_s2x_s2s4_mhtdc", "fID_s4x_mhtdc", "fID_dEdeg_z41_mhtdc"};
        for (int i = 0; i < kSci42E; ++i) expressions[i] = TString("FrsMultiHitData.") + names[i];
        expressions[kSci42E] = "FrsHitData.fsci_e_42";
    }

    bool Read(TChain& tree, const char* selection, const char* what)
    {
        TString columns;
        for (const auto& expression : expressions) columns += (columns.IsNull() ? "" : ":") + expression;
        std::cout << "Reading " << tree.GetEntries() << " entries..." << std::endl;
        tree.SetEstimate(-1);
        const Long64_t rows = tree.Draw(columns, selection, "goff para");
        ions.assign(kQuantities, {});
        for (Long64_t row = 0; row < rows; ++row)
        {
            if (!(tree.GetVal(kAoQ)[row] > 0 && tree.GetVal(kZ41)[row] > 0)) continue;
            for (int i = 0; i < kQuantities; ++i) ions[i].push_back(tree.GetVal(i)[row]);
        }
        fromTree = !ions[kAoQ].empty();
        if (fromTree)
            std::cout << ions[kAoQ].size() << " identified ions, from " << what
                      << (fCorrected ? " with corrected A/Q" : "") << "\n";
        return fromTree;
    }

    static TH2* Find(TDirectory* directory, const TString& name)
    {
        for (auto* entry : *directory->GetListOfKeys())
        {
            auto* key = static_cast<TKey*>(entry);
            const TClass* type = TClass::GetClass(key->GetClassName());
            if (!type) continue;
            if (type->InheritsFrom(TH2::Class()) && name == key->GetName()) return key->ReadObject<TH2>();
            if (!type->InheritsFrom(TDirectory::Class())) continue;
            if (auto* found = Find(directory->GetDirectory(key->GetName()), name)) return found;
        }
        return nullptr;
    }

    bool FindHistograms(const std::vector<TString>& files, const TString& suffix)
    {
        if (files.size() != 1) return false;
        std::unique_ptr<TFile> file(TFile::Open(files.front()));
        if (!file || file->IsZombie()) return false;
        for (const auto& kind : kCuts)
        {
            TString name = kind.histogram;
            // The TAC histogram with corrected A/Q is saved under a different pattern.
            if (fCorrected && kind.x == kAoQ)
            {
                if (kind.y == kZ41) name = suffix.IsNull() ? "h2_Z_vs_AoQs2s4_corr" : "h2_Z41_vs_AoQs2s4_corr";
                else if (suffix.IsNull()) continue; // x2 and x4 are only saved against the uncorrected A/Q
            }
            // The multi-hit x2 and x4 histograms are only saved against the corrected A/Q.
            else if (!suffix.IsNull() && (kind.y == kX2 || kind.y == kX4)) continue;
            std::unique_ptr<TH2> histogram(Find(file.get(), name + suffix));
            if (!histogram || histogram->GetEntries() == 0) continue;
            histogram->SetDirectory(nullptr);
            fHistograms[kind.name] = std::move(histogram);
        }
        if (!fHistograms.count(kCuts.front().name))
        {
            fHistograms.clear();
            return false;
        }
        std::cout << "Using the " << (suffix.IsNull() ? "TAC" : "multi-hit TDC") << " histograms of " << files.front()
                  << (fCorrected ? " with corrected A/Q" : "")
                  << ".\nHistograms cannot show how cuts work together. A file with the evt tree or an ion table can.\n";
        return true;
    }
};

class Drawer
{
public:
    explicit Drawer(Source& source) : fSource(source) {}
    ~Drawer()
    {
        if (!WindowOpen()) fCanvas.release();
    }

    // Cuts for one ion. Returns the number of cuts in its file.
    int DrawIon(const TString& ion)
    {
        fIon = ion;
        fFile = ion + ".root";
        fKnownIon = ParseIon(ion, fZ, fA);
        fCuts.clear();
        if (!LoadExisting()) return 0;

        const CutKind* kind = &kCuts.front();
        if (!fCuts.empty()) kind = Menu();
        while (kind)
        {
            if (!DrawCut(*kind) && fCuts.empty()) break;
            kind = Menu();
        }
        return fCuts.size();
    }

private:
    Source& fSource;
    TString fIon, fFile;
    bool fKnownIon = false;
    int fZ = 0, fA = 0;
    std::map<std::string, std::unique_ptr<TCutG>> fCuts;
    std::unique_ptr<TCanvas> fCanvas;
    std::unique_ptr<TH2> fPlot;
    std::unique_ptr<TMarker> fCross;
    std::unique_ptr<TLatex> fMark;

    static bool WindowOpen() { return gROOT->GetListOfCanvases()->FindObject("frs_gate"); }

    bool LoadExisting()
    {
        if (gSystem->AccessPathName(fFile)) return true;
        std::unique_ptr<TFile> file(TFile::Open(fFile));
        if (!file || file->IsZombie())
        {
            std::cerr << fFile << " exists, but is not a ROOT file. Choose another name\n";
            return false;
        }
        for (const auto& kind : kCuts)
            if (auto* cut = file->Get<TCutG>(kind.name))
            {
                Forget(cut);
                fCuts[kind.name].reset(cut);
            }
        if (fCuts.empty() && file->GetNkeys() > 0)
        {
            std::cerr << fFile << " exists and has no cut that c4Root applies. Choose another name, "
                      << "or use rename_frs_gate_cuts.C if it is an older gate file\n";
            return false;
        }
        std::cout << fFile << " exists. New cuts are added to it, and a cut you draw again is replaced\n";
        return true;
    }

    // ROOT keeps its own list of cuts and deletes those in a canvas. The cuts here belong to this class.
    static void Forget(TCutG* cut)
    {
        gROOT->GetListOfSpecials()->Remove(cut);
        cut->SetBit(kCanDelete, false);
    }

    bool Passes(std::size_t ion, const char* except = "") const
    {
        for (const auto& kind : kCuts)
        {
            const auto cut = fCuts.find(kind.name);
            if (cut == fCuts.end() || TString(except) == kind.name) continue;
            if (!cut->second->IsInside(fSource.ions[kind.x][ion], fSource.ions[kind.y][ion])) return false;
        }
        return true;
    }

    const CutKind* Menu()
    {
        std::cout << "\n" << fIon << " has:";
        for (const auto& kind : kCuts)
            if (fCuts.count(kind.name)) std::cout << "  [" << kind.label << "]";
        if (fSource.fromTree)
        {
            Long64_t passed = 0;
            for (std::size_t ion = 0; ion < fSource.ions[kAoQ].size(); ++ion) passed += Passes(ion);
            std::cout << "\n" << passed << " of " << fSource.ions[kAoQ].size() << " ions pass";
        }
        std::cout << "\nAnother cut makes the gate stricter:\n";
        for (std::size_t i = 0; i < kCuts.size(); ++i)
            if (fSource.Has(kCuts[i]))
                std::cout << "  " << i + 1 << "  " << kCuts[i].label << (fCuts.count(kCuts[i].name) ? " (draw again)" : "") << "\n";
        while (!inputEnded)
        {
            const TString answer = Ask("Number, or Enter if this gate is finished: ");
            if (answer.IsNull()) return nullptr;
            const int choice = answer.IsDigit() ? answer.Atoi() : 0;
            if (choice >= 1 && choice <= int(kCuts.size()) && fSource.Has(kCuts[choice - 1])) return &kCuts[choice - 1];
            std::cout << "Type one of the numbers above\n";
        }
        return nullptr;
    }

    // Where the ion should be, fully stripped, if the calibration is right.
    bool Expected(Quantity quantity, double& value, double& range) const
    {
        if (!fKnownIon || (quantity != kAoQ && quantity != kZ41 && quantity != kZ42)) return false;
        value = quantity == kAoQ ? double(fA) / fZ : fZ;
        range = quantity == kAoQ ? 0.08 : 4;
        return true;
    }

    // The range that holds nearly all ions.
    static void FullRange(std::vector<double> values, double& low, double& high)
    {
        std::sort(values.begin(), values.end());
        low = values[values.size() / 200];
        high = values[values.size() - 1 - values.size() / 200];
        const double margin = high > low ? 0.1 * (high - low) : 1;
        low -= margin;
        high += margin;
    }

    bool Plot(const CutKind& kind, bool zoom)
    {
        double x = 0, y = 0, xRange = 0, yRange = 0;
        const bool xKnown = Expected(kind.x, x, xRange), yKnown = Expected(kind.y, y, yRange);
        if (!WindowOpen())
        {
            fCanvas.release(); // ROOT deleted it when the window was closed
            fCanvas.reset(new TCanvas("frs_gate", "Draw a gate", 1000, 750));
            fCanvas->SetRightMargin(0.13);
        }
        fCanvas->Clear();
        fCross.reset();
        fMark.reset();
        if (fSource.fromTree)
        {
            std::vector<double> xs, ys;
            for (std::size_t ion = 0; ion < fSource.ions[kAoQ].size(); ++ion)
            {
                const double xValue = fSource.ions[kind.x][ion], yValue = fSource.ions[kind.y][ion];
                if (!Passes(ion, kind.name) || !std::isfinite(xValue) || !std::isfinite(yValue)) continue;
                if (zoom && ((xKnown && std::abs(xValue - x) > xRange) || (yKnown && std::abs(yValue - y) > yRange))) continue;
                xs.push_back(xValue);
                ys.push_back(yValue);
            }
            if (xs.empty())
            {
                if (zoom && (xKnown || yKnown))
                {
                    std::cout << "No ions near the expected position of " << fIon << ", so here are all of them\n";
                    return Plot(kind, false);
                }
                std::cout << "No ions to show\n";
                return false;
            }
            double xLow = x - xRange, xHigh = x + xRange, yLow = y - yRange, yHigh = y + yRange;
            if (!zoom || !xKnown) FullRange(xs, xLow, xHigh);
            if (!zoom || !yKnown) FullRange(ys, yLow, yHigh);
            // Few ions need wide bins to show up as a group.
            const int bins = xs.size() < 20000 ? 200 : 500;
            fPlot = std::make_unique<TH2D>("frs_gate_plot", "", bins, xLow, xHigh, bins, yLow, yHigh);
            fPlot->SetDirectory(nullptr);
            for (std::size_t i = 0; i < xs.size(); ++i) fPlot->Fill(xs[i], ys[i]);
        }
        else
        {
            fPlot = fSource.Histogram(kind);
            if (zoom)
            {
                if (xKnown) fPlot->GetXaxis()->SetRangeUser(x - xRange, x + xRange);
                if (yKnown) fPlot->GetYaxis()->SetRangeUser(y - yRange, y + yRange);
                if (fPlot->Integral() == 0)
                {
                    std::cout << "No ions near the expected position of " << fIon << ", so here are all of them\n";
                    return Plot(kind, false);
                }
            }
        }
        fPlot->SetTitle(TString::Format("%s: click around the ion, double-click to close;%s;%s", fIon.Data(),
                                        kLabels[kind.x], kLabels[kind.y]));
        fPlot->SetStats(false);
        fCanvas->cd();
        fCanvas->SetLogz();
        fPlot->Draw("colz");
        const auto old = fCuts.find(kind.name);
        if (old != fCuts.end())
        {
            old->second->SetLineColor(kGray + 1);
            old->second->SetLineWidth(2);
            old->second->Draw("same");
        }
        if (xKnown && yKnown)
        {
            // Where the ion should be, a guide for the eye.
            fCross = std::make_unique<TMarker>(x, y, kPlus);
            fCross->SetMarkerColor(kRed);
            fCross->SetMarkerSize(2);
            fCross->Draw();
            fMark = std::make_unique<TLatex>(x, y, "  " + fIon);
            fMark->SetTextAlign(11);
            fMark->SetTextSize(0.03);
            fMark->SetTextColor(kRed);
            fMark->Draw();
        }
        fCanvas->Update();
        return true;
    }

    double CountInside(const CutKind& kind, const TCutG& cut, double& total) const
    {
        double inside = 0;
        total = 0;
        if (fSource.fromTree)
        {
            for (std::size_t ion = 0; ion < fSource.ions[kAoQ].size(); ++ion)
            {
                if (!Passes(ion, kind.name)) continue;
                ++total;
                inside += cut.IsInside(fSource.ions[kind.x][ion], fSource.ions[kind.y][ion]);
            }
            return inside;
        }
        for (int i = 1; i <= fPlot->GetNbinsX(); ++i)
            for (int j = 1; j <= fPlot->GetNbinsY(); ++j)
            {
                const double content = fPlot->GetBinContent(i, j);
                total += content;
                if (content && cut.IsInside(fPlot->GetXaxis()->GetBinCenter(i), fPlot->GetYaxis()->GetBinCenter(j)))
                    inside += content;
            }
        return inside;
    }

    // Remove a cut that is not closed yet. ROOT would otherwise add the next clicks to it.
    void ClearDrawing()
    {
        gROOT->SetEditorMode();
        if (!WindowOpen()) return;
        fCanvas->cd();
        TCreatePrimitives::PolyLine(kButton1Double, 0, 0, kCutG);
        while (auto* leftover = gROOT->GetListOfSpecials()->FindObject("CUTG")) delete leftover;
    }

    // The cut drawn with the mouse. Null if the window is closed or Enter is pressed before the cut is closed.
    TCutG* WaitForCut()
    {
        ClearDrawing();
        gROOT->SetEditorMode("CutG"); // The scissors of the toolbar
        while (WindowOpen())
        {
            gSystem->ProcessEvents();
            if (gROOT->GetEditorMode() == 0) // ROOT leaves this mode when the cut is closed
            {
                if (WindowOpen())
                    if (auto* cut = fCanvas->GetListOfPrimitives()->FindObject("CUTG")) return static_cast<TCutG*>(cut);
                gROOT->SetEditorMode("CutG");
            }
            pollfd input{STDIN_FILENO, POLLIN, 0};
            if (poll(&input, 1, 20) > 0)
            {
                const std::string answer = ReadLine("");
                if (answer != "?" && answer != "help") break;
                PrintInstructions();
                std::cout << "Carry on in the plot: double-click to close the cut. (Enter here = skip)" << std::endl;
            }
        }
        ClearDrawing();
        return nullptr;
    }

    bool DrawCut(const CutKind& kind)
    {
        std::cout << "\n" << fIon << ", " << kind.label << "\n";
        if (!Plot(kind, true)) return false;
        bool zoomFirst = !fKnownIon;
        while (!inputEnded)
        {
            if (zoomFirst) Ask("Zoom if you want, by dragging along an axis. Then press Enter to draw: ");
            zoomFirst = false;
            if (!WindowOpen() && !Plot(kind, true)) return false;
            std::cout << "In the plot: click around the ion, double-click to close the cut. (Enter here = skip)" << std::endl;
            std::unique_ptr<TCutG> cut(WaitForCut());
            if (!cut)
            {
                std::cout << "No cut drawn\n";
                return false;
            }
            Forget(cut.get());
            cut->SetLineColor(kRed);
            cut->SetLineWidth(2);
            fCanvas->Modified();
            fCanvas->Update();

            double total = 0;
            const double inside = CountInside(kind, *cut, total);
            std::cout << inside << " of " << total << " ions are inside\n";
            if (inside == 0) std::cout << "The cut is empty: draw it again\n";
            std::string answer;
            do answer = Ask("Enter = save,  r = draw again,  w = show the whole plot,  s = skip this cut: ");
            while (!inputEnded && !answer.empty() && answer != "r" && answer != "w" && answer != "s");

            if (answer.empty() && !inputEnded)
            {
                if (!WindowOpen()) cut.release(); // Deleted with the window
                // The points can have been moved with the mouse, so count again.
                if (cut && CountInside(kind, *cut, total) > 0) return Save(kind, std::move(cut));
                std::cout << "Not saved: " << (cut ? "a gate without ions" : "the window was closed") << "\n";
                answer = "r";
            }
            if (cut && WindowOpen()) fCanvas->GetListOfPrimitives()->Remove(cut.get());
            if (answer == "s") return false;
            if (answer == "w")
            {
                if (!Plot(kind, false)) return false;
                zoomFirst = true;
            }
            else if (WindowOpen())
            {
                fCanvas->Modified();
                fCanvas->Update();
            }
        }
        return false;
    }

    bool Save(const CutKind& kind, std::unique_ptr<TCutG> cut)
    {
        fCanvas->Clear();
        cut->SetName(kind.name);
        cut->SetTitle(fIon);
        cut->SetVarX(fSource.expressions[kind.x]);
        cut->SetVarY(fSource.expressions[kind.y]);
        std::unique_ptr<TFile> file(TFile::Open(fFile, "UPDATE"));
        if (!file || file->IsZombie() || cut->Write(kind.name, TObject::kOverwrite) == 0)
        {
            std::cerr << "Cannot write " << fFile << " in " << gSystem->WorkingDirectory() << "\n";
            return false;
        }
        file->Close();
        fCuts[kind.name] = std::move(cut);
        std::cout << "Saved in " << fFile << "\n";
        return true;
    }
};
} // namespace frs_gate_drawing

void draw_frs_gate(const char* files = "", const char* options = "")
{
    using namespace frs_gate_drawing;
    inputEnded = false;
    if (TString(files) == "help" || (TString(files).IsNull() && gROOT->GetListOfFiles()->IsEmpty()))
    {
        PrintInstructions();
        return;
    }
    if (gROOT->IsBatch())
    {
        std::cerr << "This needs a window to draw in. Start ROOT without -b, and use ssh -Y if you work remotely\n";
        return;
    }

    std::vector<TString> names;
    if (!TString(files).IsNull())
    {
        std::unique_ptr<TObjArray> list(TString(files).Tokenize(", "));
        for (auto* entry : *list) names.push_back(entry->GetName());
    }
    else
        for (auto* file : *gROOT->GetListOfFiles()) names.push_back(file->GetName());

    Source source;
    if (!source.Open(names, options)) return;

    std::cout << "\nType ? at any time for step-by-step instructions\n";
    std::vector<TString> finished;
    {
        Drawer drawer(source);
        while (!inputEnded)
        {
            const TString ion = Ask(finished.empty() ? "\nWhich ion, for example 166Tb? "
                                                     : "\nNext ion, or Enter to stop: ");
            if (ion.IsNull()) break;
            if (ion.Contains("/") || ion.Contains(" ") || ion.EndsWith(".root"))
            {
                std::cout << "Type only a name, without a folder, spaces or .root\n";
                continue;
            }
            if (drawer.DrawIon(ion) > 0 && std::find(finished.begin(), finished.end(), ion) == finished.end())
                finished.push_back(ion);
        }
    }
    if (finished.empty()) return;
    std::cout << "\nTo use the gates, put this in your run macro:\n\n  std::vector<FrsGate*> frsGates{\n";
    for (const auto& ion : finished)
        std::cout << "    new FrsGate(\"" << ion << "\", \"" << gSystem->WorkingDirectory() << "/" << ion << ".root\"),\n";
    std::cout << "  };\n" << std::endl;
}
