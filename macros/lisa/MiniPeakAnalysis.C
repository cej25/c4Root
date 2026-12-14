// Usage in ROOT:
//
// [0] root -l 
// [1] .L MiniPeakAnalysis.C
// [2] MiniPeakAnalysis(inputRootHisto, outputRootFitResults, outputTxtFitResults)
//


   // ================ //
   //     preamble     //
   // ================ //


#include <TROOT.h>
#include <TFile.h>
#include <TH1.h>
#include <TF1.h>
#include <TCanvas.h>
#include <TKey.h>
#include <TDirectory.h>
#include <TPad.h>

#include <TString.h>
#include <TObjArray.h>
#include <TObjString.h>
#include <cstdio>

#include <iostream>
#include <fstream>
#include <iomanip>
#include <cmath>

using namespace std;

struct HistInfo { 
    TString number;
    int z;
    int x;
    int y;
};

HistInfo ParseHistName(const TString &name) { 

    HistInfo info;
    
    TObjArray *tokens = name.Tokenize("_");
    
    int nTokens = tokens->GetEntries();
    
    if (nTokens < 4) {
    	delete tokens;
    	return info;
    }
    
    //Last token = zxy
    TString zxy = ((TObjString*)tokens->At(nTokens-1))->GetString();
    
    // Second to last token = number or number-number
    info.number = ((TObjString*)tokens->At(nTokens-2))->GetString();
    
    if (zxy.Length() == 3) {
    	info.z = zxy[0] - '0';
    	info.x = zxy[1] - '0';
    	info.y = zxy[2] - '0';
    }
    
    delete tokens;
    
    return info;
}

TF1 *FitGaussian(TH1 *hist, double mean, double sigma) {

    double fitMin = mean - 0.3 * sigma;
    double fitMax = mean + 0.3 * sigma;

    TF1 *fitFunc = new TF1(
        Form("fitMain_%s", hist->GetName()),
        "gaus",
        fitMin,
        fitMax
    );

    // initial parameters
    fitFunc->SetParameter(0, 1.0); // amplitude
    fitFunc->SetParameter(1, mean); // mean
    fitFunc->SetParameter(2, sigma); // sigma

    hist->Fit(fitFunc, "RQ0N"); // R = range, Q = quiet

    return fitFunc;
}

TF1 *FitGaussianMiniPeak(TH1 *hist, double mean, double sigma) {

    double fitMin = mean - 0.5 * sigma;
    double fitMax = mean + 0.5 * sigma;

    TF1 *fitFuncMiniPeak = new TF1(
        Form("fitMini_%s", hist->GetName()),
        "gaus",
        fitMin,
        fitMax
    );

    //initial parameters
    fitFuncMiniPeak->SetParameter(0, 1.0); // amplitude
    fitFuncMiniPeak->SetParameter(1, mean); // mean
    fitFuncMiniPeak->SetParameter(2, sigma); // sigma

    hist->Fit(fitFuncMiniPeak, "RQ0N"); // R = range, Q = quiet

    return fitFuncMiniPeak;
}


double Computefwhm(double sigma) {
    return 2.0 * TMath::Sqrt(2.0 * TMath::Log(2.0)) * sigma;
}

double ComputeResolution(double fwhmMainPeak, double mean) {
    return (fwhmMainPeak / mean) * 100;
}

bool IsSelected(int z, int x, int y) {

    if ( (z == 1) && (x < 3) && (y < 2) )
        return true;
        
    if ( (z == 2) && (x < 3 && x > 0) && (y < 2) )
        return true;
        
    if ( (z == 2) && (x == 0) && (y == 1) )
        return true;
        
    if ( (z == 2) && (x == 3) && (y == 0) )
        return true;
        
   
    return false;
}


   // ============== //
   //      main      //
   // ============== //


void MiniPeakAnalysis(const char *inputRootHisto = "/data/Groups/wimmer/laboratory/histos/preamp_4340_2cards_0000_histo.root",
                  const char *outputRootFitResults = "/data/Groups/wimmer/laboratory/results/Resolution_Fits.root",
                  const char *outputTxtFitResults = "/data/Groups/wimmer/laboratory/results/Resolution.dat") {

//void MiniPeakAnalysis(const char *inputRootHisto = "/data/Groups/wimmer/laboratory/histos/preamp_4340_2cards_0000_histo.root",
                  //const char *outputTxtFitResults = "/data/Groups/wimmer/laboratory/results/Resolution.dat") {

    //gROOT->SetBatch(kTRUE);

    // Open input ROOT file
    TFile *inputFile = TFile::Open(inputRootHisto, "READ");
    
    TString pdfName = outputRootFitResults;
	pdfName.ReplaceAll(".root", ".pdf");

    if (!inputFile || inputFile->IsZombie()) {
        std::cout << "ERROR: Cannot open input file!" << std::endl;
        return;
    }

    // Navigate to the directory with the individual histos within the input ROOT file
    
    //versoek/febex
    //TDirectory *dir1 = dynamic_cast<TDirectory *>(inputFile->Get("LISA/Energy/Febex/Channels"));
    TDirectory *dir1 = dynamic_cast<TDirectory *>(inputFile->Get("LISA/Energy/MWD/Channels"));
    
    //tamex
    
    //TDirectory *dir1 = dynamic_cast<TDirectory *>(inputFile->Get("LISA_FAST/Diamond/SlowToT/Layer_1"));
    //TDirectory *dir2 = dynamic_cast<TDirectory *>(inputFile->Get("LISA_FAST/Diamond/SlowToT/Layer_2"));


    //if (!dir1 || !dir2) {
	if (!dir1)  {
        std::cout << "Error: directory not found!"
                << std::endl;
        inputFile->Close();
        return;
    	}

    // Output ROOT file for canvases
    TFile *outputFile = TFile::Open(outputRootFitResults, "RECREATE");

    // Output TXT stats file
    std::ofstream StatsFile(outputTxtFitResults);
    StatsFile << std::fixed << std::setprecision(2);

    StatsFile << std::setw(35) << "name"
            << std::setw(15) << "SN"
            << std::setw(5) << "z"
            << std::setw(5) << "x"
            << std::setw(5) << "y"
            << std::setw(15) << "mean (main)"
            << std::setw(15) << "fwhm (main)"
            << std::setw(20) << "resolution (main)"
            << std::setw(15) << "mean (little)"
            << std::setw(15) << "fwhm (little)"
            << std::setw(20) << "resolution (little)"
            << std::setw(15) << "mean ratio"
            << std::setw(15) << "mean ratio err"
            << std::setw(15) << "Int(Main)"
            << std::setw(15) << "Int(Mini)"
            << std::setw(15) << "Int ratio"
            << std::endl;
            
            
           
            
    //StatsFile << std::setw(30) << "name"
          //<< std::setw(15) << "SN"
            //<< std::setw(5) << "z"
            //<< std::setw(5) << "x"
            //<< std::setw(5) << "y"
            //<< std::setw(15) << "mean"
            //<< std::setw(15) << "sigma"
            //<< std::setw(15) << "FWHM"
            //<< std::setw(15) << "resolution"
            //<< std::endl;

    StatsFile << "-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------"
            << std::endl;


    double mean = -1;
    double sigma = -1;
    double fitMeanMainPeak = -1;
    double fitMeanErrorMainPeak = -1;
    double integralMainPeak = -1;
    double fitMeanMiniPeak = -1;
    double fitMeanErrorMiniPeak = -1;
    double fitSigmaMiniPeak = -1;
    double integralMiniPeak = -1;
    double fitMeanRatio = -1;
    double fitMeanRatioErr = -1;
    double integralratio = -1;
    double fitSigma = -1;
    double fwhmMainPeak = -1;
    double resolutionMainPeak = -1;
    double fwhmMiniPeak = -1;
    double resolutionMiniPeak = -1;

    TKey *key;
    
    TCanvas *cAll = nullptr;

	int nCols = 2;
	int nRows = 3;
	int histosPerCanvas = nCols * nRows;
	
	int padNumber = 1;
	int canvasNumber = 1;
  //  cAll->Divide(6,6);


    TIter next1(dir1->GetListOfKeys());
    while ((key = (TKey *) next1())) {
        TObject *obj = key->ReadObj();

        // Only process TH1 objects
        if (!obj->InheritsFrom("TH1"))
            continue;

        TH1 *hist = (TH1 *) obj;

        std::cout << "\nProcessing histogram: "
                << hist->GetName() << std::endl;

        TString histName = hist->GetName();
        HistInfo info = ParseHistName(hist->GetName());
        
        if (!IsSelected(info.z, info.x, info.y)) {
			continue;
		}

        std::cout << info.number << " "
                << info.z << info.x << info.y << std::endl;


   // ======================================================================= //
   //        case 1: histogram is empty: save only zeros to stats file        //
   // ======================================================================= //


        if (hist->GetEntries() == 0 || hist->Integral() == 0) {
            std::cout << "  -> Histogram is empty! Skipping."
                    << std::endl;

            //Save statistics to TXT file
            StatsFile << std::setw(30) << hist->GetName()
                    << std::setw(15) << info.number
                    << std::setw(5) << info.z
                    << std::setw(5) << info.x
                    << std::setw(5) << info.y
                    << std::setw(15) << 0
                    << std::setw(15) << 0
                    << std::setw(20) << 0
                    << std::setw(15) << 0
                    << std::setw(15) << 0
                    << std::setw(20) << 0
                    << std::setw(15) << 0
                    << std::setw(15) << 0
                    << std::setw(15) << 0
                    << std::setw(15) << 0
                    << std::setw(15) << 0
                    << std::endl;

            continue;
        }


   // ============================================================================ //
   // case 2: histogram is not empty: fitting mean + sigma, calculating resolution //
   // ============================================================================ //


        mean = hist->GetXaxis()->GetBinCenter(hist->GetMaximumBin());
        sigma = hist->GetStdDev();
        int maxBin = hist->GetMaximumBin();
       

        std::cout << "  Initial mean  = " << mean << std::endl;
        std::cout << "  Initial sigma = " << sigma << std::endl;

        // Safety check
        if (sigma <= 0) {
            std::cout << "  -> Invalid sigma. Skipping."
                    << std::endl;
            continue;
        }

        // fit
        TF1 *fitFunc = FitGaussian(hist, mean, sigma);

        // Extract fitted parameters
        fitMeanMainPeak = fitFunc->GetParameter(1);
        fitMeanErrorMainPeak = fitFunc->GetParError(1);
        fitSigma = fitFunc->GetParameter(2);
        
        double maxContent = hist->GetBinContent(mean);

	int secondMaxBin = -1;
	double secondMaxContent = -1;

	//Define search range: 20% to 80% of maximum x-value
	double xMin = 0.55 * fitMeanMainPeak;
	double xMax = 0.65 * fitMeanMainPeak;

	//Convert x-values to bin numbers
	int binMin = hist->GetXaxis()->FindBin(xMin);
	int binMax = hist->GetXaxis()->FindBin(xMax);

	for (int i = binMin; i <= binMax; i++) {

    	// Skip the maximum bin
    	if (i == maxBin)
       	 continue;
        

    	double content = hist->GetBinContent(i);

    	if (content > secondMaxContent) {
        	secondMaxContent = content;
        	secondMaxBin = i;
   		}
	}

      double secondMaxX = hist->GetXaxis()->GetBinCenter(secondMaxBin);
        
        TF1 *fitFuncMiniPeak = FitGaussianMiniPeak(hist, secondMaxX, 13);
        
         // Extract fitted parameters
        fitMeanMiniPeak = fitFuncMiniPeak->GetParameter(1);
        fitMeanErrorMiniPeak = fitFuncMiniPeak->GetParError(1);
        fitSigmaMiniPeak = fitFuncMiniPeak->GetParameter(2);
        
        fwhmMiniPeak = Computefwhm(fitSigmaMiniPeak);
        resolutionMiniPeak = ComputeResolution(fwhmMiniPeak, fitMeanMiniPeak);
       

	// Integrate fitted Gaussian over +/- 3 sigma
	
	integralMiniPeak = fitFuncMiniPeak->Integral(
    	fitMeanMiniPeak - 3.0 * fitSigmaMiniPeak,
    	fitMeanMiniPeak + 3.0 * fitSigmaMiniPeak
	);
	
	integralMainPeak = fitFunc->Integral(
    	fitMeanMainPeak - 3.0 * fitSigma,
    	fitMeanMainPeak + 3.0 * fitSigma
	);
      	
	fitMeanRatio =  fitMeanMiniPeak /  fitMeanMainPeak;
	fitMeanRatioErr = sqrt(pow(fitMeanErrorMiniPeak / fitMeanMainPeak, 2) +pow(fitMeanErrorMainPeak * fitMeanMiniPeak / pow(fitMeanMainPeak, 2), 2));
	integralratio = integralMiniPeak / integralMainPeak;
        fwhmMainPeak = Computefwhm(fitSigma);
        resolutionMainPeak = ComputeResolution(fwhmMainPeak, fitMeanMainPeak);


        std::cout << "  Fit mean   = " << fitMeanMainPeak << std::endl;
        std::cout << "  Fit sigma  = " << fitSigma << std::endl;
        std::cout << "  fwhmMainPeak       = " << fwhmMainPeak << std::endl;
        std::cout << "  ResolutionMainPeak = " << resolutionMainPeak << std::endl;


   // ==================================================== //
   // Save histogram and fit in canvas to output ROOT file //
   // ==================================================== //


        //TCanvas *c = new TCanvas(
            //Form("fit_%s", hist->GetName()),
            //hist->GetTitle(),
           //800,
            //600
        //);
        
        //if (padNumber > 36){
        	//std::cout << "Too many pads" << std::endl;
		//break;
        //}
        
        // Neuen Pad erstellen
        

// Set individual x-axis range
double xMinRange = fitMeanMiniPeak - 6.0 * fitSigmaMiniPeak;
double xMaxRange = fitMeanMainPeak + 6.0 * fitSigma;

hist->GetXaxis()->SetRangeUser(xMinRange, xMaxRange);

if (padNumber == 1) {

    cAll = new TCanvas(
        Form("cAll_%d", canvasNumber),
        "Resolution Fits",
        1600,
        1200
    );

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
    Form("pad%d_%d", canvasNumber, padNumber),
    hist->GetTitle(),
    x1, y1, x2, y2
);

pad->SetMargin(0.15, 0.05, 0.15, 0.15);
pad->Draw();
pad->cd();

TH1 *hClone = (TH1*)hist->Clone(
    Form("%s_clone", hist->GetName())
);

hClone->SetDirectory(0);
hClone->SetFillColor(kBlue);


// Draw histogram
hClone->Draw("HIST");

// Main peak fit
fitFunc->SetLineColor(kRed);
fitFunc->Draw("SAME");

// Mini peak fit
fitFuncMiniPeak->SetLineColor(kGreen);
fitFuncMiniPeak->Draw("SAME");

pad->Modified();
pad->Update();

padNumber++;

if (padNumber > histosPerCanvas) {

    outputFile->cd();
    cAll->Write();

    if (canvasNumber == 1) {
        cAll->Print(pdfName + "(");
    } else {
        cAll->Print(pdfName);
    }

    canvasNumber++;
    padNumber = 1;
}
        
        
        
         //Write canvas to output ROOT file
        outputFile->cd();
        //c->Write();


   // ========================================================= //
   //         Save statistics to corresponding txt file         //
   // ========================================================= //


        StatsFile << std::setw(35) << hist->GetName() 
        	<< std::setw(15) << info.number
        	<< std::setw(5) << info.z
                << std::setw(5) << info.x
                << std::setw(5) << info.y
                << std::setw(15) << fitMeanMainPeak
                << std::setw(15) << fwhmMainPeak
                << std::setw(20) << resolutionMainPeak
                << std::setw(15) << fitMeanMiniPeak
                << std::setw(15) << fwhmMiniPeak
                << std::setw(20) << resolutionMiniPeak
                << std::setw(15) << fitMeanRatio
                << std::setw(15) << fitMeanRatioErr
                << std::setw(15) << integralMainPeak
                << std::setw(15) << integralMiniPeak
                << std::setw(15) << integralratio
                << std::endl;
                
        //StatsFile << std::setw(30) << hist->GetName()
                //<< std::setw(15) << info.number
                //<< std::setw(5) << info.z
                //<< std::setw(5) << info.x
                //<< std::setw(5) << info.y
                //<< std::setw(15) << fitMeanMainPeak
                //<< std::setw(15) << fitSigma
                //<< std::setw(15) << fwhmMainPeak
                //<< std::setw(15) << resolution
                //<< std::endl;

    }
    
    /*TIter next2(dir2->GetListOfKeys());
    while ((key = (TKey *) next2())) {
        TObject *obj = key->ReadObj();

        // Only process TH1 objects
        if (!obj->InheritsFrom("TH1"))
            continue;

        TH1 *hist = (TH1 *) obj;

        std::cout << "\nProcessing histogram: "
                << hist->GetName() << std::endl;

        TString histName = hist->GetName();
        HistInfo info = ParseHistName(hist->GetName());

        std::cout << info.number << " "
                << info.z << info.x << info.y << std::endl;


   // ======================================================================= //
   //        case 1: histogram is empty: save only zeros to stats file        //
   // ======================================================================= //


        if (hist->GetEntries() == 0 || hist->Integral() == 0) {
            std::cout << "  -> Histogram is empty! Skipping."
                    << std::endl;

            //Save statistics to TXT file
            StatsFile << std::setw(30) << hist->GetName()
                    << std::setw(15) << info.number
                    << std::setw(5) << info.z
                    << std::setw(5) << info.x
                    << std::setw(5) << info.y
                    << std::setw(15) << 0
                    << std::setw(15) << 0
                    << std::setw(15) << 0
                    << std::setw(15) << 0
                    << std::endl;

            continue;
        }


   // ============================================================================ //
   // case 2: histogram is not empty: fitting mean + sigma, calculating resolution //
   // ============================================================================ //


        mean = hist->GetXaxis()->GetBinCenter(hist->GetMaximumBin());
        sigma = hist->GetStdDev();
        int maxBin = hist->GetMaximumBin();
       

        std::cout << "  Initial mean  = " << mean << std::endl;
        std::cout << "  Initial sigma = " << sigma << std::endl;

        // Safety check
        if (sigma <= 0) {
            std::cout << "  -> Invalid sigma. Skipping."
                    << std::endl;
            continue;
        }

        // fit
        TF1 *fitFunc = FitGaussian(hist, mean, sigma);

        // Extract fitted parameters
        fitMeanMainPeak = fitFunc->GetParameter(1);
        fitMeanError = fitFunc->GetParError(1);
        fitSigma = fitFunc->GetParameter(2);
        
        //double maxContent = hist->GetBinContent(mean);

	//int secondMaxBin = -1;
	//double secondMaxContent = -1;

	// Define search range: 20% to 80% of maximum x-value
	//double xMin = 0.45 * fitMeanMainPeak;
	//double xMax = 0.85 * fitMeanMainPeak;

	// Convert x-values to bin numbers
	//int binMin = hist->GetXaxis()->FindBin(xMin);
	//int binMax = hist->GetXaxis()->FindBin(xMax);

	//for (int i = binMin; i <= binMax; i++) {

    	// Skip the maximum bin
    	//if (i == maxBin)
       	 //continue;
        

    	//double content = hist->GetBinContent(i);

    	//if (content > secondMaxContent) {
        	//secondMaxContent = content;
        	//secondMaxBin = i;
   		//}
	//}

      //double secondMaxX = hist->GetXaxis()->GetBinCenter(secondMaxBin);
        
        //TF1 *fitFuncMiniPeak = FitGaussianMiniPeak(hist, secondMaxX, 5);
        
         // Extract fitted parameters
        //fitMeanMiniPeak = fitFuncMiniPeak->GetParameter(1);
        //fitMeanErrorMiniPeak = fitFuncMiniPeak->GetParError(1);
        //fitSigmaMiniPeak = fitFuncMiniPeak->GetParameter(2);
        
       

	// Integrate fitted Gaussian over +/- 3 sigma
	
	//integralMiniPeak = fitFuncMiniPeak->Integral(
    	//fitMeanMiniPeak - 3.0 * fitSigmaMiniPeak,
    	//fitMeanMiniPeak + 3.0 * fitSigmaMiniPeak
	//);
	
	//integralMainPeak = fitFunc->Integral(
    	//fitMeanMainPeak - 3.0 * fitSigma,
    	//fitMeanMainPeak + 3.0 * fitSigma
	//);
      	
	//meanratio =  fitMeanMiniPeak /  fitMeanMainPeak;
	//meanratioErr = sqrt(pow(fitMeanErrorMiniPeak / fitMeanMainPeak, 2) +pow(fitMeanError * fitMeanMiniPeak / pow(fitMeanMainPeak, 2), 2));
	//integralratio = integralMiniPeak / integralMainPeak;
        fwhmMainPeak = ComputeFWHM(fitSigma);
        resolution = ComputeResolution(fwhmMainPeak, mean);


        std::cout << "  Fit mean   = " << fitMeanMainPeak << std::endl;
        std::cout << "  Fit sigma  = " << fitSigma << std::endl;
        std::cout << "  FWHM       = " << fwhmMainPeak << std::endl;
        std::cout << "  Resolution = " << resolution << std::endl;


   // ==================================================== //
   // Save histogram and fit in canvas to output ROOT file //
   // ==================================================== //


        //TCanvas *c = TCanvas new(
        //    Form("fit_%s", hist->GetName()),
        //    hist->GetTitle(),
        //   800,
        //    600
        //);
        
        //if (padNumber > 36){
        //	std::cout << "Too many pads" << std::endl;
	//	break;
        //}
        
        int idx = padNumber - 1;  // 0-based index

int col = idx % nCols;
int row = idx / nCols;

// ROOT's Y coordinates start at the bottom
double x1 = col / double(nCols);
double x2 = (col + 1) / double(nCols);

double y2 = 1.0 - row / double(nRows);
double y1 = 1.0 - (row + 1) / double(nRows);

cAll->cd();

TPad *pad = new TPad(
    Form("pad%d", padNumber),
    "",
    x1, y1, x2, y2
);

pad->SetMargin(0.15, 0.05, 0.15, 0.05);
pad->Draw();
pad->cd();

        
        TH1* hClone = (TH1*)hist->Clone(
	    Form("%s_clone", hist->GetName())
	);	
	hClone->SetDirectory(0);
        
        cAll->cd(padNumber+1);
        
        hist->SetFillColor(kBlue);
	hClone->SetFillColor(kBlue);
        hClone->Draw();
        
        fitFunc->SetLineColor(kRed);
        fitFunc->Draw("same");
       //fitFuncMiniPeak->SetLineColor(kGreen);
        //fitFuncMiniPeak->Draw("same");
        
        gPad->Modified();
        gPad->Update();
        
        std::cout << "Printing histo " << hist->GetName() << " on pad " << padNumber << std::endl;

        padNumber++;
        // Write canvas to output ROOT file
        //outputFile->cd();
        //c->Write();


   // ========================================================= //
   //         Save statistics to corresponding txt file         //
   // ========================================================= //


        //StatsFile << std::setw(35) << hist->GetName() 
        	//<< std::setw(15) << info.number
        	//<< std::setw(5) << info.z
               // << std::setw(5) << info.x
                //<< std::setw(5) << info.y
                //<< std::setw(15) << fitMeanMainPeak
                //<< std::setw(15) << fitMeanMiniPeak
                //<< std::setw(15) << meanratio
                //<< std::setw(15) << meanratioErr
                //<< std::setw(15) << integralMainPeak
                //<< std::setw(15) << integralMiniPeak
                //<< std::setw(15) << integralratio
                //<< std::endl;
                
        StatsFile << std::setw(30) << hist->GetName()
                << std::setw(15) << info.number
                << std::setw(5) << info.z
                << std::setw(5) << info.x
                << std::setw(5) << info.y
                << std::setw(15) << fitMeanMainPeak
                << std::setw(15) << fitSigma
                << std::setw(15) << fwhmMainPeak
                << std::setw(15) << resolution
                << std::endl;

    }*/

// ================= //
//      Cleanup      //
// ================= //

StatsFile.close();

// Save and print the final canvas
if (padNumber > 1) {

    outputFile->cd();
    cAll->Write();

    if (canvasNumber == 1) {
        // Only one page
        cAll->Print(pdfName);
        cAll->Print(pdfName + ")");
    } else {
        // Last page
        cAll->Print(pdfName + ")");
    }
}

outputFile->Close();
inputFile->Close();

    std::cout << "\n========================================"
            << std::endl;

    std::cout << "Analysis finished." << std::endl;
    std::cout << "Output ROOT file : " << outputRootFitResults << std::endl;
    std::cout << "Output TXT Stats file  : " << outputTxtFitResults << std::endl;

    std::cout << "========================================"
            << std::endl;
}
