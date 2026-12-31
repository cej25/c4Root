#include <TROOT.h>

// Struct should containt all subsystem h101 structures
typedef struct EXT_STR_h101_t
{   
    EXT_STR_h101_unpack_t eventheaders;
    EXT_STR_h101_fatima_onion_t fatima;
    EXT_STR_h101_fatimavme_onion_t fatimavme;
    EXT_STR_h101_bplast_onion_t bplast;
    EXT_STR_h101_bbfebex_onion_t bbfebex;
    EXT_STR_h101_bb7vme_onion_t bb7vme;
} EXT_STR_h101;


void example_online(const Int_t nev = -1, const Int_t fRunId = 1, const Int_t fExpId = 1)
{   
    // Name your experiment. Make sure all relevant directories are named identically.
    TString fExpName = "s181";

    // Define important paths.
    TString c4Root_path = gSystem->Getenv("VMCWORKDIR"); // this checkout, set by build/config.sh
    TString ucesb_path = c4Root_path + "/unpack/exps/" + fExpName + "/" + fExpName + " --debug --input-buffer=200Mi --event-sizes";
    ucesb_path.ReplaceAll("//","/");

    std::string config_path = std::string(c4Root_path.Data()) + "/config/" + std::string(fExpName.Data());

    // The experiment file lists the electronics, so this macro reads FATIMA from TAMEX, VME or both, and BB7 from FEBEX or VME.
    TExperimentConfiguration::SetExperimentFile(config_path + "/experiment.yaml");
    const bool fatima_tamex = TExperimentConfiguration::UsesDigitiser("FATIMA", "tamex");
    const bool fatima_vme = TExperimentConfiguration::UsesDigitiser("FATIMA", "vme");
    const bool bplast = TExperimentConfiguration::UsesDigitiser("bPlast", "tamex");
    const bool bb7_febex = TExperimentConfiguration::UsesDigitiser("BB7", "febex");
    const bool bb7_vme = TExperimentConfiguration::UsesDigitiser("BB7", "v775");

    TString cRunId = Form("%04d", fRunId);
    TString cExpId = Form("%03d", fExpId);
    TStopwatch timer;
    auto t = std::time(nullptr);
    auto tm = *std::localtime(&t);
    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y%m%d_%H%M%S");
    timer.Start();

    FairLogger::GetLogger()->SetLogScreenLevel("INFO");
    FairLogger::GetLogger()->SetColoredLog(true);

    // Define where to read data from. Online = stream/trans server, Nearline = .lmd file.
    TString filename = "~/lustre/gamma/s100_files/ts/168Dy_0033_0003.lmd";
    // TString outputpath = "bb7_test_output";
    // TString outputFileName = outputpath + ".root";

    // Create Online run
    Int_t refresh = 1; // Refresh rate for online histograms
    Int_t port = 7070; // Port number for online visualisation - use 5000 on lxg1301 during experiments as it has firewall access.
    FairRunOnline* run = new FairRunOnline();
    EventHeader* EvtHead = new EventHeader();
    run->SetEventHeader(EvtHead);
    run->SetRunId(1);
    // run->SetSink(new FairRootFileSink(outputFileName));
    run->ActivateHttpServer(refresh, port);
    TFolder* histograms = new TFolder("Histograms", "Histograms");
    FairRootManager::Instance()->Register("Histograms", "Histogram Folder", histograms, false);
    run->AddObject(histograms);

    // Create source using ucesb for input
    EXT_STR_h101 ucesb_struct;
    TString ntuple_options = "UNPACK"; // Define which level of data to unpack
    UcesbSource* source = new UcesbSource(filename, ntuple_options, ucesb_path, &ucesb_struct, sizeof(ucesb_struct));
    source->SetMaxEvents(nev);
    run->SetSource(source);

    // ------------------------------------------------------------------------------------ //
    // *** Load Detector Configurations *************************************************** //
    
    TFatimaTwinpeaksConfiguration::SetDetectorConfigurationFile(config_path + "/fatima/fatima_alloc_apr18.txt");
    TFatimaTwinpeaksConfiguration::SetDetectorCoefficientFile(config_path + "/fatima/fatima_cal_apr18.txt");
    TFatimaTwinpeaksConfiguration::SetDetectorTimeshiftsFile(config_path + "/fatima/fatima_timeshifts_apr20.txt");
    TFatimaTwinpeaksConfiguration::SetPromptFlashCutFile(config_path + "/fatima/fatima_prompt_flash.root");

    TFatimaVmeConfiguration::SetDetectorMapFile(config_path + "/fatima/Fatima_VME_allocation.txt");
    TFatimaVmeConfiguration::Set_QDC_E_CalFile(config_path + "/fatima/Fatima_QDC_Energy_Calibration.txt");
    TFatimaVmeConfiguration::Set_QDC_T_CalFile(config_path + "/fatima/Fatima_QDC_Time_Calibration.txt");
    TFatimaVmeConfiguration::Set_TDC_T_CalFile(config_path + "/fatima/Fatima_TDC_Time_Calibration.txt");

    if (bplast) TbPlastConfiguration::SetDetectorMapFile(config_path + "/bplast/bplast_mapping_s100.txt");
    if (bb7_vme)
    {
        TBB7VmeConfiguration::SetDetectorConfigurationFile(config_path + "/bb7/BB7_Detector_Map_s181.txt");
        TBB7VmeConfiguration::SetResidualSignalsFile(config_path + "/bb7/BB7_Residuals_Map.txt");
        TBB7VmeConfiguration::SetImplantThreshold(1500);
    }
    if (bb7_febex) TBB7FebexConfiguration::SetMappingFile(config_path + "/bb7/BB7_Detector_Map.txt");

    // ------------------------------------------------------------------------------------- //
    // *** Read Subsystems - comment out unwanted systems ********************************** //

    // EventHeader - should always be done
    UnpackReader* unpackheader = new UnpackReader((EXT_STR_h101_unpack*)&ucesb_struct.eventheaders, offsetof(EXT_STR_h101, eventheaders));
    
    source->AddReader(unpackheader);
    
    const FatimaReader::TamexInput tamex{&ucesb_struct.fatima, offsetof(EXT_STR_h101, fatima)};
    const FatimaReader::VmeInput vme{&ucesb_struct.fatimavme, offsetof(EXT_STR_h101, fatimavme)};
    auto* unpackfatima = new FatimaReader(tamex, vme);
    unpackfatima->UseExperimentFile();

    unpackfatima->SetOnline(true);
    source->AddReader(unpackfatima);

    if (fatima_tamex)
    {
        FatimaRaw2Cal* calfatima = new FatimaRaw2Cal();
        calfatima->UseFatimaRawInput(config_path + "/fatima/fine_time_23apr_beamON.root");
        calfatima->SetOnline(true);
        run->AddTask(calfatima);
    }

    if (fatima_vme)
    {
        FatimaVmeReader* unpackfatimavme = new FatimaVmeReader();
        unpackfatimavme->SetOnline(true);
        source->AddReader(unpackfatimavme);

        FatimaVmeRaw2Cal* calfatimavme = new FatimaVmeRaw2Cal();
        calfatimavme->SetOnline(true);
        run->AddTask(calfatimavme);
    }


    if (bplast)
    {
        bPlastReader* unpackbplast = new bPlastReader(&ucesb_struct.bplast, offsetof(EXT_STR_h101, bplast));
        unpackbplast->UseExperimentFile();
        unpackbplast->SetOnline(true);
        source->AddReader(unpackbplast);

        // The reader passes on the TAMEX words, and this task applies the fine times.
        bPlastRaw2Cal* calbplast = new bPlastRaw2Cal();
        calbplast->UseTamexRawInput(config_path + "/bplast/fine_time_s181_7June.root");
        calbplast->SetOnline(true);
        run->AddTask(calbplast);
    }

    if (bb7_febex || bb7_vme)
    {
        const BB7Reader::FebexInput febex{&ucesb_struct.bbfebex, offsetof(EXT_STR_h101, bbfebex)};
        const BB7Reader::VmeInput v775{&ucesb_struct.bb7vme, offsetof(EXT_STR_h101, bb7vme)};
        BB7Reader* unpackbb7 = new BB7Reader(febex, v775);
        unpackbb7->UseExperimentFile();
        unpackbb7->SetOnline(true);
        source->AddReader(unpackbb7);
    }

    if (bb7_vme)
    {
        BB7Raw2Cal* calbb7 = new BB7Raw2Cal();
        calbb7->SetOnline(true);
        run->AddTask(calbb7);
    }

    if (bb7_febex)
    {
        BB7FebexRaw2Cal* calbb7febex = new BB7FebexRaw2Cal();
        calbb7febex->SetOnline(true);
        run->AddTask(calbb7febex);
    }

    // ExampleSpectra* exampleonline = new ExampleSpectra();

    // run->AddTask(exampleonline);
    
    // Initialise
    run->Init();
    
    FairLogger::GetLogger()->SetLogScreenLevel("info");

    // Information about portnumber and main data stream
    cout << "\n\n" << endl;
    cout << "Data stream is: " << filename << endl;
    cout << "Online port server: " << port << endl;
    cout << "\n\n" << endl;

    // Run
    run->Run((nev < 0) ? nev : 0, (nev < 0) ? 0 : nev); 

    // ---------------------------------------------------------------------------------------- //
    // *** Finish Macro *********************************************************************** //
    
    timer.Stop();
    Double_t rtime = timer.RealTime();
    Double_t ctime = timer.CpuTime();
    Float_t cpuUsage = ctime / rtime;
    cout << "CPU used: " << cpuUsage << endl;
    std::cout << std::endl << std::endl;
    std::cout << "Macro finished successfully." << std::endl;
    // std::cout << "Output file is " << outputFileName << std::endl;
    std::cout << "Real time " << rtime << " s, CPU time " << ctime << " s" << std::endl << std::endl;
   // gApplication->Terminate(0);
   
   // ----------------------------------------------------------------------------------------- //
}
