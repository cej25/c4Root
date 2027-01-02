// Text and data for the guide. Edit this file to change what the pages say.
const STEPS=[
 ['An ion is identified',42,'Magnets, timing and energy loss give each ion its charge <b>Z</b> and mass-to-charge ratio <b>A/Q</b>. <code>FrsCal2Hit</code> works these out and writes <code>FrsHitData</code>. The arrow of the ion passes S1, S2 and S4 on the way.'],
 ['It stops in silicon',100,'The ion comes to rest in a silicon layer. <code>AidaCal2Hit</code> joins neighbouring strips and matches front to back, which gives the position. It writes <code>AidaImplantHits</code> and marks the ones that stopped.'],
 ['It decays',100,'Later, the nucleus emits a beta particle. AIDA records a small signal at the same position in <code>AidaDecayHits</code>, and the bPlast scintillators record its time.'],
 ['Gamma rays follow',100,'The daughter nucleus releases gamma rays. DEGAS measures their energy precisely and FATIMA measures their timing precisely.'],
 ['The pieces are joined',100,'<code>IonCorrelations</code> matches the beta to the ion that stopped there, then fills gamma spectra for that isotope alone.']];
STEPS[0][1]=78;STEPS[0][2]=STEPS[0][2].replace(' The arrow of the ion passes S1, S2 and S4 on the way.','');
const CHAINS={
 DEGAS:[['DegasReader','DegasRawData'],['DegasRaw2Cal','DegasCalData'],['DegasCal2Anl','DegasAnlData','Adds back shared energy, applies the BGO veto'],['DegasOnlineSpectra','Histograms']],
 AIDA:[['AidaReader','AidaAdcData'],['AidaUnpack2Cal','AidaImplantCalAdcData, AidaDecayCalAdcData'],['AidaCal2Hit','AidaImplantHits, AidaDecayHits','Joins strips into positions'],['AidaOnlineSpectra','Histograms']],
 bPlast:[['bPlastReader','bPlastRawData'],['bPlastRaw2Cal','bPlastTwinpeaksCalData'],['No separate task','','Calibrated hits are used directly'],['bPlastOnlineSpectra','Histograms']],
 FATIMA:[['FatimaReader','FatimaRawData'],['FatimaRaw2Cal','FatimaTwinpeaksCalData'],['No separate task','','Calibrated hits are used directly'],['FatimaOnlineSpectra','Histograms']],
 FRS:[['FrsReader','FrsSciData, FrsMusicData, FrsTpcData'],['FrsRaw2Cal','FrsCalSciData, FrsCalMusicData, FrsCalTpcData'],['FrsCal2Hit','FrsHitData','Works out Z and A/Q'],['FrsOnlineSpectra','Histograms']]};
const WINDOWS=[['FRS to AIDA',10000,20000],['AIDA decay to DEGAS',11000,17000],['AIDA decay to FATIMA',11000,18000],['AIDA decay to bPlast',12000,18000],['FRS to DEGAS',0,1000],['FRS to FATIMA',-700,-300],['FRS to bPlast',-450,-300]];
const FOLDERS=[['c4base','Logging, the event header and helpers for making histograms.'],['c4data','Definitions of raw, calibrated and hit data, and the classes that read settings files.'],['c4source','Readers and calibration tasks, one folder per detector.'],['analysis','Spectra tasks (online and nearline) and the correlation tasks.'],['unpack','UCESB descriptions of each experiment’s electronics.'],['config','Maps, calibrations, gates and time windows for each experiment.'],['macros','The ROOT macros you actually run.'],['scripts','Checks that an experiment’s description matches its unpacker.'],['tests','Small tests that need no beam data.']];
const S='<svg viewBox="0 0 130 100" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="2">';
const DETS=[
 ['FRS',S+'<path d="M5 70h20c20 0 15-40 38-40h5c23 0 18 40 38 40h19" stroke="var(--s2)" stroke-width="4"/><path d="M28 62l18-25 14 9-18 26zM72 36l14-9 18 25-14 10z" fill="var(--wash)"/></svg>','Identifies each ion before it reaches the other detectors. Scintillators give time of flight, MUSIC chambers give energy loss and TPCs give position.',{Reader:'FrsReader',Calibrate:'FrsRaw2Cal, then FrsCal2Hit',Result:'FrsHitData',Spectra:'FrsOnlineSpectra, FrsRawSpectra, FrsCalSpectra',Settings:'frs/setup_*.C, frs/crate_map.txt, gate files'},'The setup file must match the magnet settings of the run you analyse. In new macros, call <code>UseCorrectedIds()</code> on <code>FrsCal2Hit</code>, so that no value is carried over from an earlier ion. If several ions arrive close together, <code>SelectIons()</code> combines only the signals that fit one ion. It is off by default, and its limits are set in <code>TFrsConfiguration</code>. <a href="#tracking">See how an ion is followed through the FRS</a>.'],
 ['AIDA',S+'<path d="M20 25l34-15v65l-34 15zM48 25l34-15v65l-34 15zM76 25l34-15v65l-34 15z" fill="var(--wash)"/><circle cx="92" cy="48" r="6" fill="var(--s2)" stroke="none"/><path d="M4 56h84" stroke="var(--s2)"/></svg>','Double-sided silicon strip detectors where ions stop. High-range signals are implants, low-range signals are decays.',{Reader:'AidaReader',Calibrate:'AidaUnpack2Cal, then AidaCal2Hit',Result:'AidaImplantHits, AidaDecayHits',Spectra:'AidaOnlineSpectra',Settings:'AIDA/AIDA.txt'},'Set the number of layers, thresholds and front-to-back energy limits in AIDA.txt. By default, every decay in an event with an implant signal is dropped. <a href="#betweenspills">ImplantVeto keeps more of them</a>.'],
 ['BB7',S+'<rect x="30" y="15" width="70" height="70" fill="var(--wash)"/><path d="M44 15v70M58 15v70M72 15v70M86 15v70M30 29h70M30 43h70M30 57h70M30 71h70" stroke-opacity=".5"/></svg>','A 32 by 32 strip silicon detector used for implants and decays. It has FEBEX and VME readout versions.',{Reader:'BB7Reader',Calibrate:'BB7FebexRaw2Cal, then BB7FebexCal2Hit',Result:'BB7FebexImplants, BB7FebexDecays',Spectra:'BB7FebexOnlineSpectra',Settings:'bb7/BB7_Detector_Map.txt'},''],
 ['bPlast',S+'<rect x="24" y="12" width="12" height="76" fill="var(--wash)"/><rect x="92" y="12" width="12" height="76" fill="var(--wash)"/><path d="M64 50L98 34" stroke="var(--s2)" stroke-width="4"/><circle cx="64" cy="50" r="6" fill="var(--s2)" stroke="none"/></svg>','Plastic scintillators upstream and downstream of the silicon. They give a fast time for beta particles.',{Reader:'bPlastReader',Calibrate:'bPlastRaw2Cal',Result:'bPlastTwinpeaksCalData',Spectra:'bPlastOnlineSpectra',Settings:'bplast/ map and fine-time files'},'Signal size is measured as time over threshold (ToT), in nanoseconds.'],
 ['DEGAS',S+'<path d="M20 50L62 14v72z" fill="var(--wash)"/><path d="M62 14h44v72H62zM62 38h44M62 62h44"/></svg>','Germanium detectors with excellent energy resolution. Energy shared between neighbouring crystals is added back together.',{Reader:'DegasReader',Calibrate:'DegasRaw2Cal, then DegasCal2Anl',Result:'DegasAnlData',Spectra:'DegasOnlineSpectra',Settings:'degas/degas_allocation.txt, degas/degas_calibration.txt'},'Older experiments use the matching Germanium classes, which do the same job.'],
 ['BGO shields',S+'<path d="M34 50L66 24v52z" fill="var(--wash)"/><path d="M66 24h30v52H66z"/><path d="M50 14h60v12H58zM50 86h60V74H58z" fill="var(--s1)" stroke="none"/></svg>','Shields around the germanium. A signal in both means a gamma ray escaped, so DEGAS can reject that hit.',{Reader:'BGOReader',Calibrate:'BGORaw2Cal',Result:'BGOTwinpeaksCalData',Spectra:'DegasBGOOnlineSpectra',Settings:'bgo/bgo_alloc.txt, plus a coincidence window'},'Switch the veto on with DegasCal2Anl::SetBGOVeto(true).'],
 ['FATIMA',S+'<g fill="var(--wash)"><circle cx="36" cy="32" r="17"/><circle cx="74" cy="24" r="17"/><circle cx="102" cy="52" r="17"/><circle cx="74" cy="80" r="15"/><circle cx="36" cy="72" r="17"/></g><circle cx="66" cy="51" r="5" fill="var(--s2)" stroke="none"/></svg>','LaBr<sub>3</sub> scintillators with excellent timing. They measure how long excited states live, down to tens of picoseconds.',{Reader:'FatimaReader, FatimaVmeReader',Calibrate:'FatimaRaw2Cal, FatimaVmeRaw2Cal',Result:'FatimaTwinpeaksCalData, FatimaVmeQDCCalData, FatimaVmeTDCCalData',Spectra:'FatimaOnlineSpectra, FatimaTimingAnalysis',Settings:'fatima/ maps, energy and time calibrations'},'There are two readouts, TAMEX and VME, which can run side by side. A macro can take the choice from <code>experiment.yaml</code>. <a href="#yaml">See how</a>.'],
 ['Beam monitor',S+'<path d="M8 80h114"/><path d="M14 80V40M20 80V20M25 80V34M33 80V26M38 80V46M47 80V18M54 80V38M61 80V30M69 80V50M76 80V28M84 80V60M94 80V68" stroke="var(--s1)" stroke-width="3"/></svg>','Records when particles arrive at S2 and S4, to show how evenly the beam is spread over each spill.',{Reader:'BeamMonitorReader',Calibrate:'None needed',Result:'BeamMonitorS2Data, BeamMonitorS4Data',Spectra:'BeamMonitorOnlineSpectra',Settings:'None'},''],
 ['FIMP',S+'<rect x="16" y="22" width="22" height="56" fill="var(--wash)"/><rect x="54" y="22" width="22" height="56" fill="var(--wash)"/><rect x="92" y="22" width="22" height="56" fill="var(--wash)"/><path d="M4 50h122" stroke="var(--s2)"/></svg>','A newer 128-channel detector. It measures time over threshold.',{Reader:'FimpReader',Calibrate:'FimpRaw2Cal',Result:'FimpCalData',Spectra:'One online and one nearline task',Settings:'fimp/'},''],
 ['STEFAN and H10MCP',S+'<rect x="16" y="22" width="22" height="56" fill="var(--wash)"/><rect x="54" y="22" width="22" height="56" fill="var(--wash)"/><rect x="92" y="22" width="22" height="56" fill="var(--wash)"/><path d="M4 50h122" stroke="var(--s2)"/></svg>','Detectors from the 2025 HISPEC10 tests. STEFAN has silicon strips, and H10MCP uses microchannel plates for timing.',{Reader:'StefanReader, H10MCPReader',Calibrate:'StefanRaw2Cal, H10MCPRaw2Cal',Result:'StefanHitData, H10MCPTwinpeaksAnaData',Spectra:'One online and one nearline task each',Settings:'mcp/ and stefan/ in config/hispec10'},''],
 ['LISA',S+'<g fill="var(--wash)"><rect x="22" y="20" width="10" height="60"/><rect x="42" y="20" width="10" height="60"/><rect x="62" y="20" width="10" height="60"/><rect x="82" y="20" width="10" height="60"/><rect x="102" y="20" width="10" height="60"/></g><path d="M4 50h66" stroke="var(--s2)" stroke-width="4"/><path d="M70 50l52-14" stroke="var(--s2)"/></svg>','A stack of thin active diamond targets. Energy loss in each layer shows where a reaction happened. LISA’s fast detectors, LaBr<sub>3</sub> and diamond, have their own readout.',{Reader:'LisaReader',Calibrate:'LisaRaw2Ana, LisaAna2Cal, optional LisaCal2Hit. Fast detectors: LisaFastRaw2Cal',Result:'LisaCalData, LisaHitData, LisaFastCalData',Spectra:'LisaOnlineSpectra, LisaNearlineSpectra. Fast detectors: LisaFastOnlineSpectra, LisaFastNearlineSpectra',Settings:'lisa/, experiment.yaml'},'One reader handles data with White Rabbit time, data taken elsewhere with an external time, and the TAMEX readout of the fast detectors. The <a href="#yaml">experiment file</a> says which. Start from <code>macros/tests/example_lisa.C</code>. Hits also have a thickness and dE/dx if the mapping file gives the thickness, and an angle to the beam if you give a file to <code>TLisaConfiguration::SetGeometryFile()</code>. LISA is under active development, so ask the LISA team before you change it. <a href="#lisa">See how LISA finds reactions, and which macro to start from</a>.']];
const GROUPS={frs:['FRS','Beam monitor'],hispec:['LISA','STEFAN and H10MCP'],despec:['AIDA','BB7','bPlast','DEGAS','BGO shields','FATIMA','FIMP']};
const CODE={
build:`cd /path/to/ucesb
make empty -j

export FAIRROOTPATH=/path/to/fairroot
export UCESB_DIR=/path/to/ucesb

git clone https://github.com/cej25/c4Root.git
cd c4Root && mkdir build && cd build
cmake ..
# or, with ccache installed:
# cmake .. -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
# or, to compile only some detectors:
# cmake .. -DDETECTORS=DEGAS,FRS
cmake --build . -j
. ./config.sh`,
test:`cd ../macros/tests
# first set "filename" in first_test.C to an .lmd file you have
root -l -b first_test.C`,
unpack:`cd ../../unpack/exps
export UCESB_BASE_DIR=$UCESB_DIR
make s100 -j`,
macro:`cd ../../macros/tests
root -l -b 's100_tests.C("/data/run_0001.lmd", 100000, "/path/to/c4Root", "s100_out.root")'`,
view:`# in the macro
run->ActivateHttpServer(refresh, port);   // port is 6969 in s100_tests.C

# in a browser on the same machine
http://localhost:6969`,
stitchbuild:`export UCESB_BASE_DIR=/path/to/2cesb
cd unpack/exps/s100
make clean
make s100degas -j USE_INPUTFILTER=1`,
stitchmacro:`TString ucesb_path = c4Root_path + "/unpack/exps/" + fExpName
    + "/" + fExpName + "degas --input-buffer=200Mi --allow-errors"
    + " --aida --time-stitch=wr,2000 --keep-good-subevents";`,
stitchfile:`./s100degas /data/raw_0001.lmd --aida --time-stitch=wr,2000 \\
    --allow-errors --keep-good-subevents --output=/data/ts/run_0001.lmd`,
stitchold:`// after creating the UcesbSource
source->SetTimeStitcher("/path/to/ucesb/despec/despec",
                        "--aida --time-stitch=wr,2000");`,
h:`fatimaCalData = (TClonesArray*)mgr->GetObject("FatimaTwinpeaksCalData");
histograms = (TFolder*)mgr->GetObject("Histograms");

dir_example = new TDirectory("Example Spectra", "Example Spectra", "", 0);
histograms->Add(dir_example);

h1_fat_energy = MakeTH1(dir_example, "F", "h1_fat_energy",
    "Fatima Energy (Example)", 1000, 0, 2000,
    "Energy [keV]", kSpring, kBlue+2);`,
exec:`Int_t nHits = fatimaCalData->GetEntriesFast();
for (Int_t ihit = 0; ihit < nHits; ihit++)
{
    auto* hit = (FatimaTwinpeaksCalData*)fatimaCalData->At(ihit);
    if (!hit) continue;
    if (hit->Get_detector_id() == 1)
        h1_fat_energy->Fill(hit->Get_energy());
}`,
reg:`# analysis/CMakeLists.txt: add to the SRCS list
./online/example/ExampleSpectra.cxx

# analysis/CMakeLists.txt: add its folder to the include
# directories, beside ./online/degas and the others

// analysis/AnaLinkDef.h
#pragma link C++ class ExampleSpectra+;`,
use:`ExampleSpectra* example = new ExampleSpectra();
run->AddTask(example);`,
yaml:`// near the top, before the readers
TExperimentConfiguration::SetExperimentFile(
    config_path + "/experiment.yaml");

// this reader then uses TAMEX, VME or both, as listed
auto* unpackfatima = new FatimaReader(tamex, vme);
unpackfatima->UseExperimentFile();

// add a task only if its readout is in the file
if (TExperimentConfiguration::UsesDigitiser("FATIMA", "vme"))
{
    // VME calibration and spectra
}`,
select:`// SelectIons() is off by default. Times are in ns, and these
// limits are only examples: look at your own spectra first.
TFrsConfiguration::Set_scilr_mhtdc_limit(40);
TFrsConfiguration::Set_tof_limit_2111(65, 85);
TFrsConfiguration::Set_tof_limit_4121(160, 190);

FrsCal2Hit* hitfrs = new FrsCal2Hit();
hitfrs->UseCorrectedIds();
hitfrs->SelectIons();
run->AddTask(hitfrs);`,
ion:`auto* decays = new IonCorrelationsNearline("AidaDecays");
decays->SetGates(frsGates);
decays->CorrelateTargetStack("AIDA");
decays->CorrelateImplantBetas(std::chrono::milliseconds{600});
decays->SubtractRandomBackground(); // optional
decays->CorrelateGammas("DEGAS", "FATIMA");
decays->SaveIonTable("ions.root"); // optional
decays->CorrelatePlastic();
run->AddTask(decays);`,
flashdraw:`auto* cut = (TCutG*)gROOT->GetListOfSpecials()->FindObject("CUTG");
TFile file("ge_prompt_flash.root", "RECREATE");
// for FATIMA: "fatima_prompt_flash_cut"
cut->Write("ge_prompt_flash_cut");
file.Close();`,
flashuse:`// Before you create any task
TDegasConfiguration::SetDetectorTimeshiftsFile(config_path + "/degas/timeshifts.txt");
TDegasConfiguration::SetPromptFlashCut(config_path + "/degas/ge_prompt_flash.root");
TFatimaTwinpeaksConfiguration::SetDetectorTimeshiftsFile(config_path + "/fatima/timeshifts.txt");
TFatimaTwinpeaksConfiguration::SetPromptFlashCutFile(config_path + "/fatima/fatima_prompt_flash.root");

// Gammas of the ions in one FRS gate. Times in ns
auto* gammas = new FrsDegasCorrelations(gate);
gammas->SetShortLifetimeCollectionWindow(5000);
gammas->SetLongLifetimeCollectionWindow(1000, 100000);
run->AddTask(gammas);`,
noiseplot:`// First run: only the plots
decays->PlotDecayNoise();

// Second run: ignore the noisy strips
decays->SkipNoisyStrips("noisy_strips.txt");

// Only if noise is left. 10 is an example
decays->SkipNoisyEvents(10);`,
noisefind:`root -l -b -q '/path/to/c4Root/macros/util/find_noisy_strips.C("run.root", "AidaDecays_DecayNoise", "noisy_strips.txt")'`,
gatedraw:`cd /folder/for/your/gates
root -l /data/run_0001.root \\
    /path/to/c4Root/macros/util/draw_frs_gate.C`,
spills:`// The window should cover several spill periods
decays->CorrelateImplantBetas(std::chrono::seconds{30});
decays->UseDecaysBetweenSpills();`,
veto:`- ImplantVeto: 50000`,
gateuse:`std::vector<FrsGate*> frsGates{
  new FrsGate("166Tb", "/folder/for/your/gates/166Tb.root"),
};
decays->SetGates(frsGates);   // see “Correlate with an ion”`,
gatetable:`root -l -b -q 'macros/util/gate_ion_table.C("ions_*.root",
    "166Tb.root,162Eu.root", "gated.root")'`,
gatelive:`auto* decays = new IonCorrelationsOnline("LiveDecays");
decays->CorrelateTargetStack("AIDA");
decays->CorrelateImplantBetas(std::chrono::seconds{5});
decays->CorrelateGammas("DEGAS");
decays->SaveLiveIonTable("/path/to/live_ions");
run->AddTask(decays);`,
gateserve:`mkdir -p my_gates
root -l '/path/to/c4Root/macros/util/live_ion_gates.C(
    "/path/to/live_ions", "my_gates")'

# In another terminal: draw a gate on the ions so far
cd my_gates
root -l '/path/to/c4Root/macros/util/draw_frs_gate.C(
    "/path/to/live_ions/ions_*.root")'`,
val:`python3 scripts/validate_experiment.py --experiment s100

# s100 can also compare its generated headers
python3 scripts/sync_experiment.py --experiment s100 --check`};
const RUN=[['Build it','Build the empty UCESB unpacker first, then c4Root. If your lab provides FairRoot, load that environment before you start. Source <code>config.sh</code> in every new terminal. The first build takes several minutes. If you often rebuild from scratch, install ccache and use the longer <code>cmake</code> line, so that later builds reuse every file that has not changed.<br><br>To save time, you can compile only the detectors you need with <code>DETECTORS</code>. CMake remembers the choice, so use <code>-DDETECTORS=ALL</code> to go back.','build','Terminal'],['Check the installation','This macro only unpacks events. It prints a summary of the subevents it found, which shows that UCESB and c4Root can talk to each other.','test','Terminal'],['Build an experiment’s unpacker','Each experiment has its own unpacker, because each has its own electronics. This one is for s100.','unpack','Terminal'],['Run an experiment macro','The arguments are the input, the number of events (−1 for all), your c4Root folder and an output file. Leave the output empty to make live histograms only. The macro finds c4Root by itself if you have sourced <code>config.sh</code>.<br><br>Near the top, switch systems on or off with lines like <code>#define DEGAS_ON 1</code>. FRS and AIDA start switched off in this macro.','macro','Terminal'],['Watch the spectra','Open the page while the macro runs. The histograms are grouped by detector in the <b>Histograms</b> folder.<br><br>For live beam, use a <code>stream://</code> or <code>trans://</code> address as the input in place of a file.','view','Macro and browser']];
const STITCH=[['Build the unpacker with the event builder','This uses 2cesb, our version of UCESB. It is private for now, so ask Calum for access. Build c4Root against 2cesb too, with <code>UCESB_DIR</code> set to the same folder.','stitchbuild','Terminal'],['Add the options in your macro','c4Root then receives stitched events directly, from a file or a live stream. There is no separate step.<br><br>If two hits from one detector land in the same event, UCESB reports an error. <code>--keep-good-subevents</code> then drops only that detector’s data, not the whole event.','stitchmacro','Your macro'],['Or save a stitched file','Useful if you will read the same data many times. Read the new file <b>without</b> <code>--aida</code> and <code>--time-stitch</code>.','stitchfile','Terminal, in unpack/exps/s100'],['Without 2cesb','The DESPEC version of UCESB can stitch as a separate program. c4Root starts it for you and reads its output.','stitchold','Your macro']];
const MACRO=[['Set up the run','Paths, the web server and the output file.','FairRunOnline'],['Open the source','Starts the unpacker and passes it your input.','UcesbSource'],['Load settings','Detector maps, calibrations and time windows.','T…Configuration'],['Add readers and tasks','Reader, calibration, hits, spectra, then correlations. Order matters.','AddReader, AddTask'],['Run','Loops over the events until the end or your limit.','Init, Run']];
const FIX=[['“THE DATA MAY BE INCOMPLETE”','A program that feeds c4Root stopped too early: the unpacker, its helper <code>struct_writer</code>, or a separate time stitcher. c4Root ends the run and saves what it received.','Read the messages around the warning to find the program that stopped. Events may be missing from the end.'],['“The data stream has ended”','The server closed the stream, the connection was lost, or there were too many bad events. c4Root saves what it received, but does not connect again.','Read the unpacker’s messages above the warning. “Got disconnect buffer” means that the server closed the stream normally. Start c4Root again to go on.'],['The web page stops answering when the data stream pauses','By default, c4Root waits for the next event and does nothing else.','Add <code>source-&gt;SetLiveStream();</code> after <code>source</code> is created in your macro. The page and Ctrl-C then keep working. The DESPEC online macros have this line.'],['The unpacker reports many errors','One detector may be sending damaged data.','With 2cesb, the unpacker prints the errors per detector at the end. To see them live, add <code>--error-counts</code> to its options and use <code>ErrorCountReader</code> and <code>ErrorCountSpectra</code>. <code>ErrorCountSpectra.h</code> has the lines for your macro.'],['Two detectors never appear in the same event','The data is raw and has not been time-stitched.','See <a href="#stitch">Time-stitch raw data</a>.'],['“AIDA data in the same event as other data”','The file was already stitched.','Remove <code>--aida</code> and <code>--time-stitch</code>.'],['“Branch … not found”','The task that writes that branch is missing or was added later.','Add the earlier task first, and check that its detector is switched on.'],['The macro stops while loading a map or calibration','A settings file is missing or has a bad line.','Check the path and the line number printed in the message.'],['“PID gate … does NOT apply …”','The gate file uses old cut names. Every ion passes a cut that is not applied.','Run <code>macros/util/rename_frs_gate_cuts.C</code> on the file, or <a href="#gates">draw the gate again</a>.'],['“Cannot open the file of PID gate …”','The gate file does not exist, or the path is wrong.','Check the path given to <code>FrsGate</code>. The message shows it.'],['Far too many ion–beta matches, or a time spectrum that is not flat before the ion','Noise in the decay detector, or the beam spills.','Plot the noise with <code>PlotDecayNoise()</code>, then <a href="#noise">cut the noisy strips</a>. For waves that follow the spills, <a href="#betweenspills">use only the decays between them</a>.'],['Few AIDA decays while the beam is on','Every decay in an event with an implant signal is dropped by default.','Set <code>ImplantVeto</code> in <code>AIDA.txt</code>. <a href="#betweenspills">See what it does</a>.'],['The live gate page shows no ions','The first table arrives only after the implant–beta window and up to 30 s. Or the program looks in the wrong folder.','Wait for one window and 30 s. Then check that <code>SaveLiveIonTable</code> and <code>live_ion_gates.C</code> have the same folder.'],['Correlated spectra are empty','The time window misses the peak.','Add <code>WhiterabbitCorrelationOnline</code> to plot the time difference for the two systems, then adjust <code>correlations.dat</code>.'],['Z is far too low, for example near 42 instead of 65','The FRS setup file is from before 2025 and uses an older calibration formula.','Call <code>TFrsConfiguration::SetOldBetaCal(true)</code> in the macro, as <code>s100_tests.C</code> does.'],['“c4Root was built without yaml-cpp”','The macro reads <code>experiment.yaml</code>, which needs the yaml-cpp library.','Install yaml-cpp, then run CMake and build again.'],['The macro cannot find c4Root’s config or unpacker files','<code>config.sh</code> has not been loaded in this terminal, so <code>VMCWORKDIR</code> is empty.','Source <code>build/config.sh</code> from the c4Root folder you want to use.'],['The macro cannot find your data','The input path belongs to another user or machine.','Give your own file as the first argument, or change the input in the macro.']];
const EXT=[['Find the data and book a histogram','<code>Init()</code> runs once. Ask for the branch you want by name, then make a folder and a histogram. The folder appears in the web page.','h','ExampleSpectra::Init()'],['Fill it for every event','<code>Exec()</code> runs once per event. Loop over the hits, choose the ones you want and fill.','exec','ExampleSpectra::Exec()'],['Tell the build about it','<code>ExampleSpectra</code> is not built by default, so it is good practice for adding your own class. Then build again.','reg','Two files in analysis/'],['Use it in a macro','Add it after the task that writes the data it reads.','use','Your macro']];
const GATES=[['Draw it','Source <code>config.sh</code> first. Type the ion, such as <code>166Tb</code>, and the plot zooms in on the place where it should be. Click around the ion and double-click to close the shape. The script shows how many ions are inside, then saves the file.','gatedraw','Terminal'],['Use it in your macro','The script prints these lines for you when it finishes.','gateuse','Your macro'],['Or try it on a saved ion table','If you saved an ion table with <code>SaveIonTable</code>, new gates take seconds. You do not need to read the raw data again.','gatetable','Terminal, in the c4Root folder'],['Or try it while the beam is on','An online run can save its ions in a folder as it goes. c4Root makes the folder if needed. It holds at most 1000 MB, and then the oldest ions are deleted. At the rate of the S100 file that is about 2 hours, or 12 hours with the <a href="#noise">noisy strips</a> cut.','gatelive','Online macro'],['Apply gates to those ions','A second program applies every gate file in <code>my_gates</code> to all the ions in the folder, also those from before you drew the gate. It prints the address of its web page, at port 6970. A new gate appears there within seconds, and the online run is not touched.<br><br>An ion appears after its time window has passed, plus up to 30 s. So far this has been tested by playing files through an online run, not with a live data stream. The <a href="https://github.com/cej25/c4Root/blob/main/documentation/ION_CORRELATIONS.md#trying-new-gates-while-the-beam-is-on">full guide</a> has the limits.','gateserve','Two terminals, with config.sh loaded']];
