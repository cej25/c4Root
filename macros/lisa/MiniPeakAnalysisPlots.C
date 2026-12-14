
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <map>
#include <string>

#include "TCanvas.h"
#include "TGraphErrors.h"
#include "TLegend.h"
#include "TStyle.h"
#include "TColor.h"

struct Key {
    int z, x, y;

    bool operator<(const Key& other) const {
        if (z != other.z) return z < other.z;
        if (x != other.x) return x < other.x;
        return y < other.y;
    }
};

struct PointRatioEnergy {
    double ratio;
    double ratioErr;
    double energy;
    std::string run;
};

struct PointRatioRange {
    double ratio;
    double ratioErr;
    double range;
    std::string run;
};

struct PointResolutionEnergy {
    double resolution;
    double energy;
    std::string run;
};

struct PointResolutionRange {
    double resolution;
    double range;
    std::string run;
};

struct PointFWHMEnergy {
    double fwhm;
    double energy;
    std::string run;
};

struct PointFWHMRange {
    double fwhm;
    double range;
    std::string run;
};

// Marker styles and colors for each run
int GetMarkerStyle(const std::string& run)
{
    // Circle: 7Li
    if (run == "/home/lisa/versoek/out/results_dev/7Li_uncalibrated/run_0059" ||
        run == "/home/lisa/versoek/out/results_dev/7Li_uncalibrated/run_0060" ||
        run == "/home/lisa/versoek/out/results_dev/7Li_uncalibrated/run_0061" ||
        run == "/home/lisa/versoek/out/results_dev/7Li_uncalibrated/run_0065" ||
        run == "/home/lisa/versoek/out/results_dev/7Li_uncalibrated/run_0069")
        return 20;

    // Cross: 12C
    if (run == "/home/lisa/versoek/out/results_dev/12C_uncalibrated/run_0080" ||
        run == "/home/lisa/versoek/out/results_dev/12C_uncalibrated/run_0084" ||
        run == "/home/lisa/versoek/out/results_dev/12C_uncalibrated/run_0087" ||
        run == "/home/lisa/versoek/out/results_dev/12C_uncalibrated/run_0089")
        return 5;

    // Square: 16O
    if (run == "/home/lisa/versoek/out/results_dev/16O_uncalibrated/run_0091" ||
        run == "/home/lisa/versoek/out/results_dev/16O_uncalibrated/run_0094" ||
        run == "/home/lisa/versoek/out/results_dev/16O_uncalibrated/run_0095")
        return 21;
        
        // Star: 32S
   if (run == "/home/lisa/versoek/out/results_dev/32S_uncalibrated/run_0098" ||
        run == "/home/lisa/versoek/out/results_dev/32S_uncalibrated/run_0101" ||
        run == "/home/lisa/versoek/out/results_dev/32S_uncalibrated/run_0104" ||
        run == "/home/lisa/versoek/out/results_dev/32S_uncalibrated/run_0112")
        return 3;

    // Default marker for all other runs
    return 24;
}

int GetMarkerColor(const std::string& run)
{

    // Runs 59, 60, 61, 65, 69: black circles
    if (run == "/home/lisa/versoek/out/results_dev/7Li_uncalibrated/run_0059" ||
        run == "/home/lisa/versoek/out/results_dev/7Li_uncalibrated/run_0060" ||
        run == "/home/lisa/versoek/out/results_dev/7Li_uncalibrated/run_0061" ||
        run == "/home/lisa/versoek/out/results_dev/7Li_uncalibrated/run_0065" ||
        run == "/home/lisa/versoek/out/results_dev/7Li_uncalibrated/run_0069")
        return kBlack;
        
         // Runs 80, 84, 87: red crosses
    if (run == "/home/lisa/versoek/out/results_dev/12C_uncalibrated/run_0080" ||
        run == "/home/lisa/versoek/out/results_dev/12C_uncalibrated/run_0084" ||
        run == "/home/lisa/versoek/out/results_dev/12C_uncalibrated/run_0087")
        return kRed;
        
    // Runs 91, 94, 95: blue square
    if (run == "/home/lisa/versoek/out/results_dev/16O_uncalibrated/run_0091" ||
        run == "/home/lisa/versoek/out/results_dev/16O_uncalibrated/run_0094" ||
        run == "/home/lisa/versoek/out/results_dev/16O_uncalibrated/run_0095")
        return kBlue;

        
         // Runs 98,101, 104, 112: green stars
    if (run == "/home/lisa/versoek/out/results_dev/32S_uncalibrated/run_0098" ||
        run == "/home/lisa/versoek/out/results_dev/32S_uncalibrated/run_0101" ||
        run == "/home/lisa/versoek/out/results_dev/32S_uncalibrated/run_0104" ||
        run == "/home/lisa/versoek/out/results_dev/32S_uncalibrated/run_0112")
        return kGreen;
        
     return kBlack;
  }

std::string GetLegendLabel(int markerStyle, int markerColor)
{
    if (markerColor == kBlack && markerStyle == 20)
        return "7Li";

    if (markerColor == kRed && markerStyle == 5)
        return "12C";

    if (markerColor == kBlue && markerStyle == 21)
        return "16O";

    if (markerColor == kGreen && markerStyle == 3)
        return "32S";

    return "";
}


void MiniPeakAnalysisPlots()
{

    // --------------------------------------------------
    // List your runs here
    // --------------------------------------------------
    std::vector<std::string> runs = {
    //7Li
       "/home/lisa/versoek/out/results_dev/7Li_uncalibrated/run_0059",
       //"/home/lisa/versoek/out/results_dev/7Li_uncalibrated/run_0060",
       "/home/lisa/versoek/out/results_dev/7Li_uncalibrated/run_0061",
       "/home/lisa/versoek/out/results_dev/7Li_uncalibrated/run_0065",
       "/home/lisa/versoek/out/results_dev/7Li_uncalibrated/run_0069",
    //12C
       //"/home/lisa/versoek/out/results_dev/12C_uncalibrated/run_0080",
       //"/home/lisa/versoek/out/results_dev/12C_uncalibrated/run_0084",
       //"/home/lisa/versoek/out/results_dev/12C_uncalibrated/run_0087",
       //"/home/lisa/versoek/out/results_dev/12C_uncalibrated/run_0089",
    //16O
       //"/home/lisa/versoek/out/results_dev/16O_uncalibrated/run_0091",
       //"/home/lisa/versoek/out/results_dev/16O_uncalibrated/run_0094",
       //"/home/lisa/versoek/out/results_dev/16O_uncalibrated/run_0095",
    //32S
       //"/home/lisa/versoek/out/results_dev/32S_uncalibrated/run_0098",
       //"/home/lisa/versoek/out/results_dev/32S_uncalibrated/run_0101",
       //"/home/lisa/versoek/out/results_dev/32S_uncalibrated/run_0104",
       "/home/lisa/versoek/out/results_dev/32S_uncalibrated/run_0112"
        // Add the remaining runs here
    };

    // Energy map: run -> detector key -> energy
    std::map<std::string, std::map<Key, double>> energyMap;
    
    // Range map: run -> detector key -> range
    std::map<std::string, std::map<Key, double>> rangeMap;

    // Data points grouped by detector for RatiovsEnergy
    std::map<Key, std::vector<PointRatioEnergy>> data_ratioenergy;
    
    // Data points grouped by detector for RatiovsRange
    std::map<Key, std::vector<PointRatioRange>> data_ratiorange;
    
     // Data points grouped by detector for RatiovsEnergy
    std::map<Key, std::vector<PointFWHMEnergy>> data_fwhmenergy;
    
    // Data points grouped by detector for RatiovsRange
    std::map<Key, std::vector<PointFWHMRange>> data_fwhmrange;
    
     // Data points grouped by detector for RatiovsEnergy
    std::map<Key, std::vector<PointResolutionEnergy>> data_resenergy;
    
    // Data points grouped by detector for RatiovsRange
    std::map<Key, std::vector<PointResolutionRange>> data_resrange;

    // --------------------------------------------------
    // Read energy files
    // --------------------------------------------------
    for (const auto& run : runs) {
        std::string filename = run + "_energy_range.dat";
        std::ifstream fin(filename);

        if (!fin.is_open()) {
            std::cerr << "Cannot open " << filename << '\n';
            continue;
        }

        std::string line;

        // Skip the two header lines
        std::getline(fin, line);
        std::getline(fin, line);

        while (std::getline(fin, line)) {
            if (line.empty()) continue;

            std::stringstream ss(line);

            Key k;
            double energy;
            double range;

            if (!(ss >> k.z >> k.x >> k.y >> energy >> range))
                continue;

            energyMap[run][k] = energy;
            rangeMap[run][k] = range;
        }
    }

    // --------------------------------------------------
    // Read histogram files and collect data points (resolution file)
    // --------------------------------------------------
    //for (const auto& run : runs) {
    //    std::string filename =
    //        run + "_resolution.dat";
//
//        std::ifstream fin(filename);
//
//        if (!fin.is_open()) {
//            std::cerr << "Cannot open " << filename << '\n';
//            continue;
//        }
//
//        std::string line;
//
//        // Skip the two header lines
//        std::getline(fin, line);
//        std::getline(fin, line);
//
//        while (std::getline(fin, line)) {
//            if (line.empty()) continue;
//
//            std::stringstream ss(line);
//
//            std::string histName, SN;
//            int z, x, y;
//            double mean, sigma, fwhm, resolution;
//
//            if (!(ss >> histName >> SN
//                     >> z >> x >> y
//                     >> mean >> sigma >> fwhm >> resolution))
//                continue;
//
//            Key k{z, x, y};
//
//            // Find energy for this detector and run
//            auto itRun = energyMap.find(run);
//            if (itRun == energyMap.end())
//                continue;
//
//            auto itEnergy = itRun->second.find(k);
//            if (itEnergy == itRun->second.end())
//                continue;
//
//            Point p;
//            p.channel = mean;
//            p.channelErr = sigma;
//            p.energy = itEnergy->second;
//            p.run = run;
//
//            // Optional exclusion from your original script
//            if (run == "run_0020" && z == 2)
//                continue;
//
//            data[k].push_back(p);
//        }
//    }
    
     // --------------------------------------------------
    // Read histogram files and collect data points (peak analysis)
    // --------------------------------------------------
    for (const auto& run : runs) {
        std::string filename =
            run + "_all_histo_minipeak.dat";

        std::ifstream fin(filename);

        if (!fin.is_open()) {
            std::cerr << "Cannot open " << filename << '\n';
            continue;
        }

        std::string line;

        // Skip the two header lines
        std::getline(fin, line);
        std::getline(fin, line);

        while (std::getline(fin, line)) {
            if (line.empty()) continue;

            std::stringstream ss(line);

            std::string histName, SN;
            int z, x, y;
            double mean_main, fwhm_main, res_main, mean_mini, fwhm_mini, res_mini, mean_ratio, mean_ratio_err, int_main, int_mini,  int_ratio;
            

            if (!(ss >> histName >> SN
                    >> z >> x >> y
                     >> mean_main >> fwhm_main >> res_main >> mean_mini >> fwhm_mini >> res_mini >> mean_ratio >> mean_ratio_err >> int_main >> int_mini >>  int_ratio))
                continue;

            Key k{z, x, y};

           // Find energy for this detector and run
            auto itRun1 = energyMap.find(run);
            if (itRun1 == energyMap.end())
                continue;

           auto itEnergy = itRun1->second.find(k);
            if (itEnergy == itRun1->second.end())
                continue;

            PointRatioEnergy p_ratioenergy;
            p_ratioenergy.ratio = mean_ratio;
            p_ratioenergy.ratioErr = mean_ratio_err;
            p_ratioenergy.energy = itEnergy->second;
            p_ratioenergy.run = run;
            
            PointFWHMEnergy p_fwhmenergy;
            p_fwhmenergy.fwhm = fwhm_mini;
            p_fwhmenergy.energy = itEnergy->second;
            p_fwhmenergy.run = run;
            
            PointResolutionEnergy p_resenergy;
            p_resenergy.resolution = res_mini;
            p_resenergy.energy = itEnergy->second;
            p_resenergy.run = run;


            data_ratioenergy[k].push_back(p_ratioenergy);
            data_fwhmenergy[k].push_back(p_fwhmenergy);
            data_resenergy[k].push_back(p_resenergy);
            
            // Find range for this detector and run
            auto itRun2 = rangeMap.find(run);
            if (itRun2 == rangeMap.end())
                continue;

           auto itRange = itRun2->second.find(k);
            if (itRange == itRun2->second.end())
                continue;

            PointRatioRange p_ratiorange;
            p_ratiorange.ratio = mean_ratio;
            p_ratiorange.ratioErr = mean_ratio_err;
            p_ratiorange.range = itRange->second;
            p_ratiorange.run = run;
            
            PointFWHMRange p_fwhmrange;
            p_fwhmrange.fwhm = fwhm_mini;
            p_fwhmrange.range = itRange->second;
            p_fwhmrange.run = run;
            
            PointResolutionRange p_resrange;
            p_resrange.resolution = res_mini;
            p_resrange.range = itRange->second;
            p_resrange.run = run;

            data_ratiorange[k].push_back(p_ratiorange); 
            data_fwhmrange[k].push_back(p_fwhmrange); 
            data_resrange[k].push_back(p_resrange); 
            
        }
    }
    
   // --------------------------------------------------
// Group detector keys by z
// --------------------------------------------------
std::map<int, std::vector<Key>> detectorsByZ_ratioenergy;

for (const auto& entry : data_ratioenergy) {
    if (!entry.second.empty()) {
        detectorsByZ_ratioenergy[entry.first.z].push_back(entry.first);
    }
}

std::map<int, std::vector<Key>> detectorsByZ_ratiorange;

for (const auto& entry : data_ratiorange) {
    if (!entry.second.empty()) {
        detectorsByZ_ratiorange[entry.first.z].push_back(entry.first);
    }
}

std::map<int, std::vector<Key>> detectorsByZ_fwhmenergy;

for (const auto& entry : data_fwhmenergy) {
    if (!entry.second.empty()) {
        detectorsByZ_fwhmenergy[entry.first.z].push_back(entry.first);
    }
}

std::map<int, std::vector<Key>> detectorsByZ_fwhmrange;

for (const auto& entry : data_fwhmrange) {
    if (!entry.second.empty()) {
        detectorsByZ_fwhmrange[entry.first.z].push_back(entry.first);
    }
}

std::map<int, std::vector<Key>> detectorsByZ_resenergy;

for (const auto& entry : data_resenergy) {
    if (!entry.second.empty()) {
        detectorsByZ_resenergy[entry.first.z].push_back(entry.first);
    }
}

std::map<int, std::vector<Key>> detectorsByZ_resrange;

for (const auto& entry : data_resrange) {
    if (!entry.second.empty()) {
        detectorsByZ_resrange[entry.first.z].push_back(entry.first);
    }
}

// --------------------------------------------------
// Create one canvas for each z value
// --------------------------------------------------
for (const auto& zEntry : detectorsByZ_ratioenergy) {

    int z = zEntry.first;
    const std::vector<Key>& detectors = zEntry.second;

    int nCols = 4;  // fewer columns -> larger plots
    int nRows = (detectors.size() + nCols - 1) / nCols;

    TCanvas* c = new TCanvas(
        Form("c_ratioenergy_z%d", z),
        Form("MiniPeak to MainPeak Ratio (mean) vs Energy for Layer z = %d", z),
        1600,
        300 * nRows
    );

    c->Divide(nCols, nRows, 0.001, 0.001);
    

    // --------------------------------------------------
    // Plot each detector for this z
    // --------------------------------------------------
    for (size_t i = 0; i < detectors.size(); ++i) {

        const Key& k = detectors[i];
        const std::vector<PointRatioEnergy>& pts = data_ratioenergy.at(k);

        if (pts.empty()) continue;

        c->cd(i + 1);
        gPad->SetMargin(0.15, 0.05, 0.15, 0.15);

        // One graph per run
        std::map<std::string, TGraphErrors*> graphs;

        for (const auto& p_ratioenergy : pts) {

            if (graphs.find(p_ratioenergy.run) == graphs.end()) {
                graphs[p_ratioenergy.run] = new TGraphErrors();
            }

            TGraphErrors* gr = graphs[p_ratioenergy.run];

            int n = gr->GetN();

            gr->SetPoint(n, p_ratioenergy.energy, p_ratioenergy.ratio);
            gr->SetPointError(n, 0.0, p_ratioenergy.ratioErr);
        }

        // Create multigraph
        TMultiGraph* mg = new TMultiGraph();

       TLegend *legend = new TLegend(0.70, 0.65, 0.98, 0.80);

        legend->SetBorderSize(0);
        legend->SetFillStyle(0);
        legend->SetTextSize(0.05);

        // Add all run graphs
        std::set<std::pair<int, int>> legendStyles;
        
        for (const auto& item : graphs) {

                const std::string& run = item.first;
    TGraphErrors* gr = item.second;

    int markerStyle = GetMarkerStyle(run);
    int markerColor = GetMarkerColor(run);

    gr->SetMarkerStyle(markerStyle);
    gr->SetMarkerColor(markerColor);
    gr->SetLineColor(markerColor);
    gr->SetMarkerSize(0.9);

    mg->Add(gr, "P");

    // Add only one legend entry for each style/color combination
    std::pair<int, int> styleKey(markerStyle, markerColor);
    

   if (legendStyles.insert(styleKey).second) {

    std::string label = GetLegendLabel(markerStyle, markerColor);

    legend->AddEntry(gr, label.c_str(), "p");
}
        }

        // Draw all runs for this detector
        mg->SetTitle(
            Form("z=%d, x=%d, y=%d;Energy[MeV];MeanRatio",
                 k.z, k.x, k.y)
        );

        mg->Draw("A");
	mg->GetHistogram()->SetTitleSize(0.08);
        mg->GetXaxis()->SetTitleSize(0.06);
        mg->GetYaxis()->SetTitleSize(0.06);
        mg->GetXaxis()->SetLabelSize(0.04);
        mg->GetYaxis()->SetLabelSize(0.04);
        mg->GetYaxis()->SetRangeUser(0.2, 1.0);

        // Uncomment if you want a legend in every detector plot
         legend->Draw();

        std::cout << "Plotted detector "
                  << k.z << " " << k.x << " " << k.y
                  << " with " << pts.size()
                  << " data points\n";
    }

    c->Update();

    // Save one PDF per z
    c->SaveAs(
        Form("/home/lisa/versoek/out/results_dev/MeanRatiovsEnergyPlot_z%d.pdf",
             z)
    );

    std::cout << "Finished plotting z = "
              << z << '\n';
}

for (const auto& zEntry : detectorsByZ_ratiorange) {

    int z = zEntry.first;
    const std::vector<Key>& detectors = zEntry.second;

    int nCols = 4;  // fewer columns -> larger plots
    int nRows = (detectors.size() + nCols - 1) / nCols;

    TCanvas* c1 = new TCanvas(
        Form("c_ratiorange_z%d", z),
        Form("MiniPeak to MainPeak Ratio (mean) vs Range for Layer z = %d", z),
        
        1600,
        300 * nRows
    );

    c1->Divide(nCols, nRows, 0.001, 0.001);
    

    // --------------------------------------------------
    // Plot each detector for this z
    // --------------------------------------------------
    for (size_t i = 0; i < detectors.size(); ++i) {

        const Key& k = detectors[i];
        const std::vector<PointRatioRange>& pts = data_ratiorange.at(k);

        if (pts.empty()) continue;

        c1->cd(i + 1);
        gPad->SetMargin(0.15, 0.05, 0.15, 0.15);

        // One graph per run
        std::map<std::string, TGraphErrors*> graphs;

        for (const auto& p_ratiorange : pts) {

            if (graphs.find(p_ratiorange.run) == graphs.end()) {
                graphs[p_ratiorange.run] = new TGraphErrors();
            }

            TGraphErrors* gr = graphs[p_ratiorange.run];

            int n = gr->GetN();

            gr->SetPoint(n, p_ratiorange.range, p_ratiorange.ratio);
            gr->SetPointError(n, 0.0, p_ratiorange.ratioErr);
        }

        // Create multigraph
        TMultiGraph* mg = new TMultiGraph();

        TLegend *legend = new TLegend(0.70, 0.65, 0.98, 0.80);

        legend->SetBorderSize(0);
        legend->SetFillStyle(0);
        legend->SetTextSize(0.05);

        // Add all run graphs
        std::set<std::pair<int, int>> legendStyles;
        
        for (const auto& item : graphs) {

                const std::string& run = item.first;
    TGraphErrors* gr = item.second;

    int markerStyle = GetMarkerStyle(run);
    int markerColor = GetMarkerColor(run);

    gr->SetMarkerStyle(markerStyle);
    gr->SetMarkerColor(markerColor);
    gr->SetLineColor(markerColor);
    gr->SetMarkerSize(0.9);

    mg->Add(gr, "P");

    // Add only one legend entry for each style/color combination
    std::pair<int, int> styleKey(markerStyle, markerColor);
    

   if (legendStyles.insert(styleKey).second) {

    std::string label = GetLegendLabel(markerStyle, markerColor);

    legend->AddEntry(gr, label.c_str(), "p");
}
        }

        // Draw all runs for this detector
        mg->SetTitle(
            Form("z=%d, x=%d, y=%d;Range[um];MeanRatio",
                 k.z, k.x, k.y)
        );

        mg->Draw("A");
	mg->GetHistogram()->SetTitleSize(0.08);
        mg->GetXaxis()->SetTitleSize(0.06);
        mg->GetYaxis()->SetTitleSize(0.06);
        mg->GetXaxis()->SetLabelSize(0.04);
        mg->GetYaxis()->SetLabelSize(0.04);
        mg->GetYaxis()->SetRangeUser(0.2, 1.0);

        // Uncomment if you want a legend in every detector plot
         legend->Draw();

        std::cout << "Plotted detector "
                  << k.z << " " << k.x << " " << k.y
                  << " with " << pts.size()
                  << " data points\n";
    }

    c1->Update();

    // Save one PDF per z
    c1->SaveAs(
        Form("/home/lisa/versoek/out/results_dev/RangevsRatioyPlot_z%d.pdf",
             z)
    );

    std::cout << "Finished plotting z = "
              << z << '\n';
}

for (const auto& zEntry : detectorsByZ_fwhmenergy) {

    int z = zEntry.first;
    const std::vector<Key>& detectors = zEntry.second;

    int nCols = 4;  // fewer columns -> larger plots
    int nRows = (detectors.size() + nCols - 1) / nCols;

    TCanvas* c = new TCanvas(
        Form("c_fwhmenergy_z%d", z),
        Form("FWHM(MiniPeak) vs Energy for Layer z = %d", z),
        1600,
        300 * nRows
    );

    c->Divide(nCols, nRows, 0.001, 0.001);
    

    // --------------------------------------------------
    // Plot each detector for this z
    // --------------------------------------------------
    for (size_t i = 0; i < detectors.size(); ++i) {

        const Key& k = detectors[i];
        const std::vector<PointFWHMEnergy>& pts = data_fwhmenergy.at(k);

        if (pts.empty()) continue;

        c->cd(i + 1);
        gPad->SetMargin(0.15, 0.05, 0.15, 0.15);

        // One graph per run
        std::map<std::string, TGraphErrors*> graphs;

        for (const auto& p_fwhmenergy : pts) {

            if (graphs.find(p_fwhmenergy.run) == graphs.end()) {
                graphs[p_fwhmenergy.run] = new TGraphErrors();
            }

            TGraphErrors* gr = graphs[p_fwhmenergy.run];

            int n = gr->GetN();

            gr->SetPoint(n, p_fwhmenergy.energy, p_fwhmenergy.fwhm);
            gr->SetPointError(n, 0.0, 0.0);
        }

        // Create multigraph
        TMultiGraph* mg = new TMultiGraph();

       TLegend *legend = new TLegend(0.70, 0.65, 0.98, 0.80);

        legend->SetBorderSize(0);
        legend->SetFillStyle(0);
        legend->SetTextSize(0.05);

        // Add all run graphs
        std::set<std::pair<int, int>> legendStyles;
        
        for (const auto& item : graphs) {

                const std::string& run = item.first;
    TGraphErrors* gr = item.second;

    int markerStyle = GetMarkerStyle(run);
    int markerColor = GetMarkerColor(run);

    gr->SetMarkerStyle(markerStyle);
    gr->SetMarkerColor(markerColor);
    gr->SetLineColor(markerColor);
    gr->SetMarkerSize(0.9);

    mg->Add(gr, "P");

    // Add only one legend entry for each style/color combination
    std::pair<int, int> styleKey(markerStyle, markerColor);
    

   if (legendStyles.insert(styleKey).second) {

    std::string label = GetLegendLabel(markerStyle, markerColor);

    legend->AddEntry(gr, label.c_str(), "p");
}
        }

        // Draw all runs for this detector
        mg->SetTitle(
            Form("z=%d, x=%d, y=%d;Energy[MeV];FWHM(MiniPeak)",
                 k.z, k.x, k.y)
        );

        mg->Draw("A");
	mg->GetHistogram()->SetTitleSize(0.08);
        mg->GetXaxis()->SetTitleSize(0.06);
        mg->GetYaxis()->SetTitleSize(0.06);
        mg->GetXaxis()->SetLabelSize(0.04);
        mg->GetYaxis()->SetLabelSize(0.04);
        mg->GetYaxis()->SetRangeUser(0.0, 10.0);

        // Uncomment if you want a legend in every detector plot
         legend->Draw();

        std::cout << "Plotted detector "
                  << k.z << " " << k.x << " " << k.y
                  << " with " << pts.size()
                  << " data points\n";
    }

    c->Update();

    // Save one PDF per z
    c->SaveAs(
        Form("/home/lisa/versoek/out/results_dev/fwhmMiniPeakvsEnergyPlot_z%d.pdf",
             z)
    );

    std::cout << "Finished plotting z = "
              << z << '\n';
}

for (const auto& zEntry : detectorsByZ_fwhmrange) {

    int z = zEntry.first;
    const std::vector<Key>& detectors = zEntry.second;

    int nCols = 4;  // fewer columns -> larger plots
    int nRows = (detectors.size() + nCols - 1) / nCols;

    TCanvas* c = new TCanvas(
        Form("c_fwhmrange_z%d", z),
        Form("FWHM(MiniPeak) vs Range for Layer z = %d", z),
        1600,
        300 * nRows
    );

    c->Divide(nCols, nRows, 0.001, 0.001);
    

    // --------------------------------------------------
    // Plot each detector for this z
    // --------------------------------------------------
    for (size_t i = 0; i < detectors.size(); ++i) {

        const Key& k = detectors[i];
        const std::vector<PointFWHMRange>& pts = data_fwhmrange.at(k);

        if (pts.empty()) continue;

        c->cd(i + 1);
        gPad->SetMargin(0.15, 0.05, 0.15, 0.15);

        // One graph per run
        std::map<std::string, TGraphErrors*> graphs;

        for (const auto& p_fwhmrange : pts) {

            if (graphs.find(p_fwhmrange.run) == graphs.end()) {
                graphs[p_fwhmrange.run] = new TGraphErrors();
            }

            TGraphErrors* gr = graphs[p_fwhmrange.run];

            int n = gr->GetN();

            gr->SetPoint(n, p_fwhmrange.range, p_fwhmrange.fwhm);
            gr->SetPointError(n, 0.0, 0.0);
        }

        // Create multigraph
        TMultiGraph* mg = new TMultiGraph();

       TLegend *legend = new TLegend(0.70, 0.65, 0.98, 0.80);

        legend->SetBorderSize(0);
        legend->SetFillStyle(0);
        legend->SetTextSize(0.05);

        // Add all run graphs
        std::set<std::pair<int, int>> legendStyles;
        
        for (const auto& item : graphs) {

                const std::string& run = item.first;
    TGraphErrors* gr = item.second;

    int markerStyle = GetMarkerStyle(run);
    int markerColor = GetMarkerColor(run);

    gr->SetMarkerStyle(markerStyle);
    gr->SetMarkerColor(markerColor);
    gr->SetLineColor(markerColor);
    gr->SetMarkerSize(0.9);

    mg->Add(gr, "P");

    // Add only one legend entry for each style/color combination
    std::pair<int, int> styleKey(markerStyle, markerColor);
    

   if (legendStyles.insert(styleKey).second) {

    std::string label = GetLegendLabel(markerStyle, markerColor);

    legend->AddEntry(gr, label.c_str(), "p");
}
        }

        // Draw all runs for this detector
        mg->SetTitle(
            Form("z=%d, x=%d, y=%d;Range[MeV];FWHM(MiniPeak)",
                 k.z, k.x, k.y)
        );

        mg->Draw("A");
	mg->GetHistogram()->SetTitleSize(0.08);
        mg->GetXaxis()->SetTitleSize(0.06);
        mg->GetYaxis()->SetTitleSize(0.06);
        mg->GetXaxis()->SetLabelSize(0.04);
        mg->GetYaxis()->SetLabelSize(0.04);
        mg->GetYaxis()->SetRangeUser(0, 10.0);

        // Uncomment if you want a legend in every detector plot
         legend->Draw();

        std::cout << "Plotted detector "
                  << k.z << " " << k.x << " " << k.y
                  << " with " << pts.size()
                  << " data points\n";
    }

    c->Update();

    // Save one PDF per z
    c->SaveAs(
        Form("/home/lisa/versoek/out/results_dev/fwhmMiniPeakvsRangePlot_z%d.pdf",
             z)
    );

    std::cout << "Finished plotting z = "
              << z << '\n';
}

for (const auto& zEntry : detectorsByZ_resrange) {

    int z = zEntry.first;
    const std::vector<Key>& detectors = zEntry.second;

    int nCols = 4;  // fewer columns -> larger plots
    int nRows = (detectors.size() + nCols - 1) / nCols;

    TCanvas* c = new TCanvas(
        Form("c_resrange_z%d", z),
        Form("Resolution(MiniPeak) vs Range for Layer z = %d", z),
        1600,
        300 * nRows
    );

    c->Divide(nCols, nRows, 0.001, 0.001);
    

    // --------------------------------------------------
    // Plot each detector for this z
    // --------------------------------------------------
    for (size_t i = 0; i < detectors.size(); ++i) {

        const Key& k = detectors[i];
        const std::vector<PointResolutionRange>& pts = data_resrange.at(k);

        if (pts.empty()) continue;

        c->cd(i + 1);
        gPad->SetMargin(0.15, 0.05, 0.15, 0.15);

        // One graph per run
        std::map<std::string, TGraphErrors*> graphs;

        for (const auto& p_resrange : pts) {

            if (graphs.find(p_resrange.run) == graphs.end()) {
                graphs[p_resrange.run] = new TGraphErrors();
            }

            TGraphErrors* gr = graphs[p_resrange.run];

            int n = gr->GetN();

            gr->SetPoint(n, p_resrange.range, p_resrange.resolution);
            gr->SetPointError(n, 0.0, 0.0);
        }

        // Create multigraph
        TMultiGraph* mg = new TMultiGraph();

       TLegend *legend = new TLegend(0.70, 0.65, 0.98, 0.80);

        legend->SetBorderSize(0);
        legend->SetFillStyle(0);
        legend->SetTextSize(0.05);

        // Add all run graphs
        std::set<std::pair<int, int>> legendStyles;
        
        for (const auto& item : graphs) {

                const std::string& run = item.first;
    TGraphErrors* gr = item.second;

    int markerStyle = GetMarkerStyle(run);
    int markerColor = GetMarkerColor(run);

    gr->SetMarkerStyle(markerStyle);
    gr->SetMarkerColor(markerColor);
    gr->SetLineColor(markerColor);
    gr->SetMarkerSize(0.9);

    mg->Add(gr, "P");

    // Add only one legend entry for each style/color combination
    std::pair<int, int> styleKey(markerStyle, markerColor);
    

   if (legendStyles.insert(styleKey).second) {

    std::string label = GetLegendLabel(markerStyle, markerColor);

    legend->AddEntry(gr, label.c_str(), "p");
}
        }

        // Draw all runs for this detector
        mg->SetTitle(
            Form("z=%d, x=%d, y=%d;Range[MeV];Resolution(MiniPeak)",
                 k.z, k.x, k.y)
        );

        mg->Draw("A");
	mg->GetHistogram()->SetTitleSize(0.08);
        mg->GetXaxis()->SetTitleSize(0.06);
        mg->GetYaxis()->SetTitleSize(0.06);
        mg->GetXaxis()->SetLabelSize(0.04);
        mg->GetYaxis()->SetLabelSize(0.04);
        mg->GetYaxis()->SetRangeUser(0, 10.0);

        // Uncomment if you want a legend in every detector plot
         legend->Draw();

        std::cout << "Plotted detector "
                  << k.z << " " << k.x << " " << k.y
                  << " with " << pts.size()
                  << " data points\n";
    }

    c->Update();

    // Save one PDF per z
    c->SaveAs(
        Form("/home/lisa/versoek/out/results_dev/resolutionMiniPeakvsRangePlot_z%d.pdf",
             z)
    );

    std::cout << "Finished plotting z = "
              << z << '\n';
}

for (const auto& zEntry : detectorsByZ_resenergy) {

    int z = zEntry.first;
    const std::vector<Key>& detectors = zEntry.second;

    int nCols = 4;  // fewer columns -> larger plots
    int nRows = (detectors.size() + nCols - 1) / nCols;

    TCanvas* c = new TCanvas(
        Form("c_resenergy_z%d", z),
        Form("Resolution(MiniPeak) vs Energy for Layer z = %d", z),
        1600,
        300 * nRows
    );

    c->Divide(nCols, nRows, 0.001, 0.001);
    

    // --------------------------------------------------
    // Plot each detector for this z
    // --------------------------------------------------
    for (size_t i = 0; i < detectors.size(); ++i) {

        const Key& k = detectors[i];
        const std::vector<PointResolutionEnergy>& pts = data_resenergy.at(k);

        if (pts.empty()) continue;

        c->cd(i + 1);
        gPad->SetMargin(0.15, 0.05, 0.15, 0.15);

        // One graph per run
        std::map<std::string, TGraphErrors*> graphs;

        for (const auto& p_resenergy : pts) {

            if (graphs.find(p_resenergy.run) == graphs.end()) {
                graphs[p_resenergy.run] = new TGraphErrors();
            }

            TGraphErrors* gr = graphs[p_resenergy.run];

            int n = gr->GetN();

            gr->SetPoint(n, p_resenergy.energy, p_resenergy.resolution);
            gr->SetPointError(n, 0.0, 0.0);
        }

        // Create multigraph
        TMultiGraph* mg = new TMultiGraph();

      TLegend *legend = new TLegend(0.70, 0.65, 0.98, 0.80);

        legend->SetBorderSize(0);
        legend->SetFillStyle(0);
        legend->SetTextSize(0.05);

        // Add all run graphs
        std::set<std::pair<int, int>> legendStyles;
        
        for (const auto& item : graphs) {

                const std::string& run = item.first;
    TGraphErrors* gr = item.second;

    int markerStyle = GetMarkerStyle(run);
    int markerColor = GetMarkerColor(run);

    gr->SetMarkerStyle(markerStyle);
    gr->SetMarkerColor(markerColor);
    gr->SetLineColor(markerColor);
    gr->SetMarkerSize(0.9);

    mg->Add(gr, "P");

    // Add only one legend entry for each style/color combination
    std::pair<int, int> styleKey(markerStyle, markerColor);
    

   if (legendStyles.insert(styleKey).second) {

    std::string label = GetLegendLabel(markerStyle, markerColor);

    legend->AddEntry(gr, label.c_str(), "p");
}
        }

        // Draw all runs for this detector
        mg->SetTitle(
            Form("z=%d, x=%d, y=%d;Energy[MeV];Resolution(MiniPeak)",
                 k.z, k.x, k.y)
        );

        mg->Draw("A");
	mg->GetHistogram()->SetTitleSize(0.08);
        mg->GetXaxis()->SetTitleSize(0.06);
        mg->GetYaxis()->SetTitleSize(0.06);
        mg->GetXaxis()->SetLabelSize(0.04);
        mg->GetYaxis()->SetLabelSize(0.04);
        mg->GetYaxis()->SetRangeUser(0.0, 10.0);

        // Uncomment if you want a legend in every detector plot
         legend->Draw();

        std::cout << "Plotted detector "
                  << k.z << " " << k.x << " " << k.y
                  << " with " << pts.size()
                  << " data points\n";
    }

    c->Update();

    // Save one PDF per z
    c->SaveAs(
        Form("/home/lisa/versoek/out/results_dev/resolutionMiniPeakvsEnergyPlot_z%d.pdf",
             z)
    );

    std::cout << "Finished plotting z = "
              << z << '\n';
}



std::cout << "Plotting complete.\n";
    
    //TCanvas* cAll = new TCanvas(
      //  "cAll", "Data Points", 1800, 1500);

    //cAll->Divide(5, 10, 0.001, 0.001);

    //int padNumber = 0;

    // --------------------------------------------------
    // Plot each detector without fitting
    // --------------------------------------------------
    //for (const auto& entry : data) {
      //  if (padNumber >= 50) {
        //    std::cerr << "More than 50 detectors; "
          //            << "remaining plots omitted.\n";
          //  break;
       // }

        //const Key& k = entry.first;
        //const std::vector<Point>& pts = entry.second;

        //if (pts.empty()) continue;

       // cAll->cd(++padNumber);
        //gPad->SetMargin(0.15, 0.05, 0.15, 0.15);

        // One graph per run, overlaid in the same pad
        //std::map<std::string, TGraphErrors*> graphs;

      // for (const auto& p : pts) {

    //std::cout << "Processing run: "
             // << p.run << std::endl;

   // if (graphs.find(p.run) == graphs.end()) {

       // std::cout << "Creating graph for "
                 // << p.run << std::endl;

       // graphs[p.run] = new TGraphErrors();
   // }

   // TGraphErrors* gr = graphs[p.run];

   // int n = gr->GetN();

   // gr->SetPoint(n, p.channel, p.energy);
   // gr->SetPointError(n, p.channelErr, 0.0);
//}

//std::cout << "\nNumber of different runs: "
       //   << graphs.size() << std::endl;

      // Create multigraph
//TMultiGraph* mg = new TMultiGraph();

//TLegend *legend = new TLegend(0.70, 0.65, 0.98, 0.80);

//legend->SetBorderSize(0);
//legend->SetFillStyle(0);
//legend->SetTextSize(0.035);

// Add all run graphs
//for (const auto& item : graphs) {

   // const std::string& run = item.first;
   // TGraphErrors* gr = item.second;

  //  gr->SetMarkerStyle(GetMarkerStyle(run));
  //  gr->SetMarkerColor(GetMarkerColor(run));
  //  gr->SetLineColor(GetMarkerColor(run));
  //  gr->SetMarkerSize(1.2);

 //   mg->Add(gr, "P");

//    legend->AddEntry(gr, run.c_str(), "p");

//    std::cout << run
//              << " : " << gr->GetN()
//              << " points" << std::endl;
//}


    // Draw all graphs together
//mg->SetTitle(
//    Form("z=%d, x=%d, y=%d;Channel;Energy",
//         k.z, k.x, k.y));

//mg->Draw("A");

//mg->GetXaxis()->SetTitleSize(0.05);
//mg->GetYaxis()->SetTitleSize(0.05);
//mg->GetXaxis()->SetLabelSize(0.04);
//mg->GetYaxis()->SetLabelSize(0.04);

//legend->Draw();

//        std::cout << "Plotted detector "
//                  << k.z << " " << k.x << " " << k.y
//                  << " with " << pts.size()
//                  << " data points\n";
//    }

//    cAll->Update();

    // Optional: save the canvas
 //   cAll->SaveAs("/home/lisa/versoek/out/results_dev/ADCvsEnergyPlot.pdf");

//    std::cout << "Plotting complete.\n";
}


