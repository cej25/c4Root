// Finds strips that count far more decay hits than the strips around them, and writes them to a file
// for IonCorrelations::SkipNoisyStrips. The input is the output of a run with PlotDecayNoise():
//
//   root -l -b -q 'macros/util/find_noisy_strips.C("run.root", "AidaDecays_DecayNoise", "noisy_strips.txt")'
//
// Look at decay_strip_x and decay_strip_y before using the file.

#include "TFile.h"
#include "TH2.h"
#include "TString.h"
#include "TSystem.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>

// A strip is noisy above factor times the median of the 16 strips on each side.
// Strips without counts are dead or do not exist, and are left out of the median.
int find_noisy_strips(const char* input, const char* folder, const char* output, double factor = 5)
{
    std::unique_ptr<TFile> file(TFile::Open(input));
    if (!file || file->IsZombie()) return -1;
    if (!gSystem->AccessPathName(output))
    {
        std::cerr << output << " exists already. Choose another output file\n";
        return -1;
    }

    std::vector<TString> lines;
    for (const char side : {'X', 'Y'})
    {
        const TString name = TString::Format("%s/decay_strip_%c", folder, side == 'X' ? 'x' : 'y');
        const auto* strips = file->Get<TH2>(name);
        if (!strips)
        {
            std::cerr << "No " << name << " in " << input << ". Was PlotDecayNoise() on?\n";
            return -1;
        }
        const int bins = strips->GetNbinsX();
        for (int dssd = 1; dssd <= strips->GetNbinsY(); ++dssd)
        {
            const double total = strips->Integral(1, bins, dssd, dssd);
            double noisy = 0;
            for (int bin = 1; bin <= bins; ++bin)
            {
                const double counts = strips->GetBinContent(bin, dssd);
                std::vector<double> around;
                for (int other = std::max(1, bin - 16); other <= std::min(bins, bin + 16); ++other)
                    if (other != bin && strips->GetBinContent(other, dssd) > 0)
                        around.push_back(strips->GetBinContent(other, dssd));
                if (counts == 0 || around.size() < 5) continue;
                std::nth_element(around.begin(), around.begin() + around.size() / 2, around.end());
                const double median = around[around.size() / 2];
                // The second condition keeps chance fluctuations out when there are few counts.
                if (counts <= factor * median || counts <= median + 5 * std::sqrt(median) + 10) continue;
                noisy += counts;
                lines.push_back(TString::Format("%d %c %d -1 # %.0f counts, %.0f around it", dssd, side, bin - 1, counts, median));
                std::cout << lines.back() << "\n";
            }
            if (total > 0)
                std::cout << "DSSD " << dssd << " " << side << ": " << 100 * noisy / total
                          << "% of the hits are on noisy strips\n";
        }
    }

    std::ofstream list(output);
    list << "# DSSD, side, strip, -1 (ignore this strip). From " << input << "\n";
    for (const auto& line : lines) list << line << "\n";
    list.close();
    if (!list)
    {
        std::cerr << "Cannot write " << output << "\n";
        return -1;
    }
    std::cout << lines.size() << " noisy strips written to " << output << "\n";
    return lines.size();
}
