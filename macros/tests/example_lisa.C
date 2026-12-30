#include <TROOT.h>

// Unpacks LISA data taken at GSI or elsewhere and saves it in a tree. Only the experiment name changes:
//   root -l -b 'example_lisa.C("run_0076_0001.lmd", "lisaext")'
// The LISA entry of config/<experiment>/experiment.yaml says which digitiser was used, febex or tamex, and whether
// the data has White Rabbit timestamps. TAMEX data (experiment lisafast) is also calibrated here.

typedef struct EXT_STR_h101_t
{
    EXT_STR_h101_unpack_t eventheaders;
    EXT_STR_h101_lisa_onion_t lisa;
    EXT_STR_h101_lisaext_onion_t lisaext;
    EXT_STR_h101_lisafast_onion_t lisafast;
} EXT_STR_h101;

void example_lisa(TString filename, TString fExpName = "lisa", const Int_t nev = -1, TString outputFileName = "example_lisa.root")
{
    TString c4Root_path = gSystem->Getenv("VMCWORKDIR"); // this checkout, set by build/config.sh
    TString ucesb_path = c4Root_path + "/unpack/exps/" + fExpName + "/" + fExpName + " --debug --input-buffer=200Mi --event-sizes --allow-errors";

    TExperimentConfiguration::SetExperimentFile(std::string(c4Root_path + "/config/" + fExpName + "/experiment.yaml"));

    FairRunOnline* run = new FairRunOnline();
    run->SetEventHeader(new EventHeader());
    run->SetRunId(1);
    run->SetSink(new FairRootFileSink(outputFileName));

    static EXT_STR_h101 ucesb_struct;
    UcesbSource* source = new UcesbSource(filename, "UNPACK,RAW", ucesb_path, &ucesb_struct, sizeof(ucesb_struct));
    source->SetMaxEvents(nev);
    run->SetSource(source);

    source->AddReader(new UnpackReader((EXT_STR_h101_unpack*)&ucesb_struct.eventheaders, offsetof(EXT_STR_h101, eventheaders)));

    const LisaReader::WhiteRabbitInput whiterabbit{&ucesb_struct.lisa, offsetof(EXT_STR_h101, lisa)};
    const LisaReader::ExternalInput external{&ucesb_struct.lisaext, offsetof(EXT_STR_h101, lisaext)};
    const LisaReader::TamexInput tamex{&ucesb_struct.lisafast, offsetof(EXT_STR_h101, lisafast)};
    LisaReader* unpacklisa = new LisaReader(whiterabbit, external, tamex);
    unpacklisa->UseExperimentFile();
    unpacklisa->SetOnline(false); // write to the tree
    source->AddReader(unpacklisa);

    if (TExperimentConfiguration::UsesDigitiser("LISA", "tamex"))
    {
        const std::string config = std::string(c4Root_path + "/config/" + fExpName + "/");
        TLisaFastConfiguration::SetDetectorConfigurationFile(config + "Lisa_Mapping_LaBr3.txt");
        TLisaFastConfiguration::SetDetectorCoefficientFile(config + "LisaFast_calibration_8oct.txt");
        TLisaFastConfiguration::SetDetectorTimeshiftsFile(config + "LisaFast_time_shift_8oct.txt");

        LisaFastRaw2Cal* lisafastraw2cal = new LisaFastRaw2Cal();
        // To make a new fine-time calibration from the first events: DoFineTimeCalOnline("fine_time.root", 100000)
        lisafastraw2cal->SetInputFileFineTimeHistos(config + "fine_time_histos_0410.root");
        lisafastraw2cal->SetOnline(false); // write to the tree
        run->AddTask(lisafastraw2cal);
    }

    run->Init();
    run->Run((nev < 0) ? nev : 0, (nev < 0) ? 0 : nev);
}
