#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <map>
#include <string>

#include "TGraphErrors.h"
#include "TF1.h"

struct Point {
    double channel;
    double channelErr;
    double energy;
};

struct Key {
    int z;
    int x;
    int y;

    bool operator<(const Key& other) const {
        if (z != other.z) return z < other.z;
        if (x != other.x) return x < other.x;
        return y < other.y;
    }
};

struct CalibrationGraph {
    TGraphErrors* graph;
    TF1* fit;
};

std::map<Key, CalibrationGraph> calibGraphs;

void GainMatchingCalibration()
{

int padNumber = 1;
 TCanvas *cAll = new TCanvas("cAll", "Calibration Fits", 1500, 1500);
  //  cAll->Divide(6,6);

int nCols = 5;
int nRows = 10;
    //------------------------------------------------------------------
    // List your runs here
    //------------------------------------------------------------------
    std::vector<std::string> runs = {
	
	"/data/Experiments/staging/2026_IKP_LISA_hermes/results/run_0004",
	"/data/Experiments/staging/2026_IKP_LISA_hermes/results/run_0006",
	"/data/Experiments/staging/2026_IKP_LISA_hermes/results/run_0009",	

    	//"/home/lisa/versoek/out/results/calibration_0-180deg/run_0020",
    	//"/home/lisa/versoek/out/results/calibration_0-180deg/run_0022",
    	//"/home/lisa/versoek/out/results/calibration_0-180deg/run_0027",
        //"/home/lisa/versoek/out/results/calibration_0-180deg/run_0036",
        //"/home/lisa/versoek/out/results/calibration_0-180deg/run_0037",
        //"/home/lisa/versoek/out/results/calibration_0-180deg/run_0044",
        //"/home/lisa/versoek/out/results/calibration_0-180deg/run_0046",
        
	//"/home/lisa/versoek/out/results_dev/resolution_febex/run_0059",
        //"/home/lisa/versoek/out/results_dev/resolution_febex/run_0060",
        //"/home/lisa/versoek/out/results_dev/resolution_febex/run_0061",
        //"/home/lisa/versoek/out/results_dev/resolution_febex/run_0065",
	//"/home/lisa/versoek/out/results_dev/resolution_febex/run_0094",
        //"/home/lisa/versoek/out/results_dev/resolution_febex/run_0101",
        //"/home/lisa/versoek/out/results_dev/resolution_febex/run_0112",

	//"/home/lisa/versoek/out/results_dev/resolution_mwd/run_0059",
        //"/home/lisa/versoek/out/results_dev/resolution_mwd/run_0060",
        //"/home/lisa/versoek/out/results_dev/resolution_mwd/run_0061",
        //"/home/lisa/versoek/out/results_dev/resolution_mwd/run_0065",
	//"/home/lisa/versoek/out/results_dev/resolution_mwd/run_0094",
        //"/home/lisa/versoek/out/results_dev/resolution_mwd/run_0101",
        //"/home/lisa/versoek/out/results_dev/resolution_mwd/run_0112",
        
        //"/home/lisa/versoek/out/results/calibration_0-0deg/run_0015", //wrong mapping for layer 2, run trees, histos and resolution macro again
        //"/home/lisa/versoek/out/results/calibration_0-0deg/run_0019",
        //"/home/lisa/versoek/out/results/calibration_0-0deg/run_0020",
        //"/home/lisa/versoek/out/results/calibration_0-0deg/run_0022",
       // "/home/lisa/versoek/out/results/calibration_0-0deg/run_0024", // doesn't work out
    };

    //------------------------------------------------------------------
    // Store energy information for each run and voxel
    //------------------------------------------------------------------
    std::map<std::string, std::map<Key,double>> energyMap;

    for (const auto& run : runs) {

        std::string energyFile = run + "_energy.dat";

        std::ifstream fin(energyFile);
        if (!fin.is_open()) {
            std::cerr << "Cannot open " << energyFile << std::endl;
            continue;
        }

        std::string line;

        // skip header
        std::getline(fin,line);
        std::getline(fin,line);

        while (std::getline(fin,line)) {

            if (line.empty()) continue;

            std::stringstream s(line);

            double col[20];
            int ncol = 0;

            while (s >> col[ncol]) ncol++;


            Key k;
            k.z = (int)col[0];
            //std:: cout << k.z << endl;
            k.x = (int)col[1];
            //std:: cout << k.x << endl;
            k.y = (int)col[2];
            //std:: cout << k.y << endl;

            double energy = col[3];
           // std:: cout << energy << endl;

            energyMap[run][k] = energy;
        }
    }

    //------------------------------------------------------------------
    // Collect calibration points
    //------------------------------------------------------------------
    std::map<Key, std::vector<Point>> calibData;

    for (const auto& run : runs) {

        std::string dataFile = run + "_0001_histo_resolution.dat";

        std::ifstream fin(dataFile);
        if (!fin.is_open()) {
            std::cerr << "Cannot open " << dataFile << std::endl;
            continue;
        }

        std::string line;

        // skip header
        std::getline(fin,line);
        std::getline(fin,line);

        while (std::getline(fin,line)) {

            if (line.empty()) continue;

            std::stringstream s(line);

        std::string histName;
	std::string SN;
	int z,x,y;
	double mean,sigma,fwhm,resolution;

	if (!(s >> histName
	        >> SN
	        >> z
	        >> x
	        >> y
	        >> mean
	        >> sigma
	        >> fwhm
	        >> resolution))
	{
    		continue;
	}

	Key k;
	k.z = z;
	k.x = x;
	k.y = y;

	double channel    = mean;
	std:: cout << k.z << k.x << k.y << " : " << channel <<  endl;
	double channelErr = sigma;

            auto itRun = energyMap.find(run);
            if (itRun == energyMap.end()) {
    		std::cout << "Run not found in energyMap!" << std::endl;
    		continue;
		}
           

            auto itEnergy = itRun->second.find(k);
            if (itEnergy == itRun->second.end()) continue;

            Point p;
            p.channel    = channel;
            p.channelErr = channelErr;
            p.energy     = itEnergy->second;
            
            //if (run == "/home/lisa/versoek/out/results/calibration_0-180deg/run_0020" && k.z == 2) {
            	//std::cout << "skip data points for layer " << k.z << " in " << run << std::endl;
            	//continue;
            //}

            calibData[k].push_back(p);
            
           std::cout << "Added point: "
          << k.z << " "
          << k.x << " "
          << k.y
          << " channel=" << p.channel
          << " energy=" << p.energy
          << std::endl;
        }
    }

	std::cout << "map size = " << calibData.size() << std::endl;
	
	std::cout << "\n========== calibData dump ==========\n";

for (const auto& entry : calibData) {
    const Key& k = entry.first;
    const std::vector<Point>& pts = entry.second;

    std::cout << "Key: "
              << k.z << " "
              << k.x << " "
              << k.y
              << "  -> nPoints = " << pts.size()
              << std::endl;

    for (const auto& p : pts) {
        std::cout << "    channel=" << p.channel
                  << "  energy=" << p.energy
                  << "  err=" << p.channelErr
                  << std::endl;
    }
}

std::cout << "====================================\n";

    //------------------------------------------------------------------
    // Fit and save results
    //------------------------------------------------------------------
    //std::ofstream fout("/home/lisa/versoek/out/results/calibration_0-0deg/Lisa_GainMatching_5x5_Versoek_0-0deg_calibtest.txt");
    std::ofstream fout("/data/Experiments/staging/2026_IKP_LISA_hermes/results/Lisa_GainMatching_3x3_hermes_MWD_v1.txt");

fout << "# z x y slope intercept\n";

for (const auto& entry : calibData) {

    const Key& k = entry.first;
    const std::vector<Point>& pts = entry.second;

    std::cout << "\n====================================\n";
    std::cout << "Detector "
              << k.z << " "
              << k.x << " "
              << k.y
              << " : "
              << pts.size()
              << " points"
              << std::endl;

    // Require at least 2 points
    if (pts.size() < 2) {
        std::cout << "Skipping: not enough points\n";
        continue;
    }


int idx = padNumber - 1;

int col = idx % nCols;
int row = idx / nCols;

double x1 = col / double(nCols);
double x2 = (col + 1) / double(nCols);

double y2 = 1.0 - row / double(nRows);
double y1 = 1.0 - (row + 1) / double(nRows);

cAll->cd();

TPad *pad = new TPad(
    Form("pad%d",padNumber),
    "",
    x1,y1,x2,y2);

pad->SetMargin(0.15,0.05,0.15,0.05);
pad->Draw();
pad->cd();
  
CalibrationGraph cg;

cg.graph = new TGraphErrors();

cg.fit = new TF1(
    Form("fit_%d_%d_%d",
         k.z,k.x,k.y),
    "pol1");
    
 cg.fit->SetParameters(0, 0.3);

for(const auto& p : pts)
{
    int n = cg.graph->GetN();

    cg.graph->SetPoint(
        n,
        p.channel,
        p.energy);

    cg.graph->SetPointError(
        n,
        p.channelErr,
        0.0);
}

cg.graph->SetMarkerStyle(20);
cg.graph->SetTitle(
    Form("z=%d x=%d y=%d",
         k.z,k.x,k.y));

calibGraphs[k] = cg;

cg.graph->Draw("AP");

TFitResultPtr fitResult =
    cg.graph->Fit(cg.fit,"S");

TLatex txt;
txt.SetNDC();

txt.DrawLatex(0.15,0.88,
    Form("m = %.5f",
    cg.fit->GetParameter(1)));

txt.DrawLatex(0.15,0.80,
    Form("b = %.5f",
    cg.fit->GetParameter(0)));
        
        
        std::cout << "Drawing detector "
          << k.z << " "
          << k.x << " "
          << k.y
          << " on pad "
          << padNumber
          << std::endl;

        padNumber++;
	

	std::cout << "Status = "
         	<< fitResult->Status()
          	<< std::endl;

	std::cout << "p0 = "
          	<< cg.fit->GetParameter(0)
          	<< std::endl;

	std::cout << "p1 = "
          	<< cg.fit->GetParameter(1)
          	<< std::endl;

   
    

    std::cout << "Fit status = "
              << fitResult->Status()
              << std::endl;
    std::cout << std::setprecision(12);
    double intercept = cg.fit->GetParameter(0);
    double slope     = cg.fit->GetParameter(1);

    std::cout << "Intercept = "
              << intercept
              << std::endl;

    std::cout << "Slope = "
              << slope
              << std::endl;

    fout << k.z << " "
         << k.x << " "
         << k.y << " "
         << slope << " "
         << intercept << "\n";
}

fout.close();

    std::cout << "Calibration done"
              << std::endl;
}
