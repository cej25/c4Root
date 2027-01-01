# c4Root

c4Root is a FairRoot-based software inspired by [R3BRoot](https://github.com/R3BRootGroup/R3BRoot) for the experimental analysis of HISPEC/DESPEC nuclear physics experiments.

Contact: calum.e.jones@gmail.com

## Development

- Calum Eoin Jones
- Johan Emil Linnestad Larsson
- Jeroen Peter Bormans
- Nicolas James Hubbard
- Elisa Maria Gandolfo
- Kathrin Wimmer

- OpenAI model Astra 6.1 and Anthropic model Opus 5.5 have been used as part of a code review to audit memory leaks and performance issues in addition to the design of improved analysis flow features.

Documentation on the usage of this software is currently in progress. Basic instructions are otherwise provided below.

## Requirements

- [ucesb](https://git.chalmers.se/expsubphys/ucesb.git)
- [FairRoot](https://github.com/FairRootGroup/FairRoot), version 18.2.1 or later
- ROOT compatible with the selected FairRoot installation
- FairLogger
- VMC
- CMake 3.11 or later

### FairSoft

FairSoft is **not a direct requirement of c4Root**, and c4Root does not require the `SIMPATH` environment variable.

Some FairRoot installations, including centrally provided or CVMFS installations, may themselves have been built against FairSoft. These installations remain fully supported. In this case, load the appropriate FairRoot/software environment before configuring c4Root; c4Root will use the ROOT, FairLogger, VMC, and other dependencies associated with that FairRoot installation.

In other words, FairSoft may still be part of the software stack used by a particular FairRoot installation, but c4Root does not depend on or search for FairSoft directly.

## UCESB setup

Before compiling c4Root, build the empty UCESB unpacker:

```bash
cd /path/to/ucesb
make empty -j
```

Individual experimental unpackers can be built later as required.

UCESB owns the checked-in `ext_h101_*.h` files. Regenerate them with the
experiment unpacker's `STRUCT_HH` output and copy the result byte for byte.
When the generated layout changes, update the reader and verify its field
registration against the unpacker.

## Compiling c4Root

Set the FairRoot and UCESB locations:

```bash
export FAIRROOTPATH=/path/to/fairroot
export UCESB_DIR=/path/to/ucesb
```

If you are using a centrally provided FairRoot environment, for example through CVMFS or a laboratory software installation, load that environment first and then set `FAIRROOTPATH` as appropriate.

Clone and build c4Root:

```bash
git clone https://github.com/cej25/c4Root.git
cd c4Root

mkdir build
cd build

cmake ..
cmake --build . -j
```

After compilation, load the generated c4Root environment:

```bash
. ./config.sh
```

The generated configuration uses the ROOT and other dependencies associated with the FairRoot installation selected during configuration.

### Compiling only some detectors

Everything is compiled by default. To compile only the detectors you need, list them when you run CMake:

```bash
cmake .. -DDETECTORS=LISA,FRS
cmake --build . -j
```

The choices are AIDA, BB7, BEAMMONITOR, BGO, BPLAST, DEGAS, FATIMA, FIMP, FRS, GERMANIUM, LISA, MCP and STEFAN. The travelling MUSIC is part of FRS. Correlations are compiled when all of their detectors are chosen, and any other detector that a chosen one needs is added automatically.

CMake remembers the choice in that build directory. To compile everything again, run `cmake .. -DDETECTORS=ALL`.

A partial build prints "Unused class rule" warnings for the classes that were left out. They are harmless.

### Faster repeat builds

A full build takes several minutes. If you often start from an empty build directory or switch between branches, install [ccache](https://ccache.dev) and tell CMake to use it:

```bash
cmake .. -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
cmake --build . -j
```

The first build takes the usual time. After that, files that have not changed since an earlier build are reused instead of compiled again. CMake remembers the choice in that build directory.

## c4Root path in macros

Do not write the path of your own checkout, such as `/u/<name>/c4Root`, in macros. Start from `VMCWORKDIR`, which `config.sh` sets to the checkout you built:

```cpp
TString c4Root_path = gSystem->Getenv("VMCWORKDIR"); // this checkout, set by build/config.sh
std::string config_path = std::string(c4Root_path.Data()) + "/config/s100";
```

If `VMCWORKDIR` is empty, `config.sh` has not been loaded in that terminal. Because the path follows `config.sh`, load the one from the checkout you want to run.

This applies to files in the repository, such as configs and unpackers. Data files can be on the shared volume or in your own space, so set those paths as needed.

`tests/test_personal_paths.py` checks macros and source files for personal c4Root paths.

Include files from `config/` and `unpack/` by their path from the top of the repository, so that a macro still works after it moves to another folder:

```cpp
R__ADD_INCLUDE_PATH($VMCWORKDIR) // find config/ and unpack/ from any macro folder
extern "C"
{
    #include "config/s100/frs/setup_des_s100_030_2024_conv.C"
}
```

`macros/despec/past_experiments` keeps the macros of completed experiments. When classes change, update these macros too. `tests/test_macro_portability.py` checks the includes and looks for removed FRS classes.

## Drawing FRS gates

`root -l run_0001.root macros/util/draw_frs_gate.C` asks for an ion, lets you draw around it and saves a gate file. See [documentation/FRS_GATES.md](documentation/FRS_GATES.md).

## Testing the installation

To test that c4Root has been compiled and configured successfully:

```bash
cd ../macros/tests
root -l -b first_tests.C
```

You should see some event processing followed by a summary of subevents.

After this, you can try a real experimental configuration. For example:

```bash
cd ../../unpack/exps
make s100 -j

cd ../../macros/despec
root -l -b s100_online.C
```

The `{experiment}_online.C` macro can read data from an LMD file or from a stream/transport server. It then performs a series of tasks on the data, such as unpacking, calibrations, analysis, correlations, and plotting spectra in histograms.

Each task can be configured for online or offline operation. Heavy-duty tasks such as analysis and correlations may be more suitable for nearline/offline analysis, where data are read from an LMD file.

If `SetOnline` is `false`, data at that task level can be written to a tree in a `.root` file defined in the macro. Individual subsystems and tasks can be disabled easily by commenting out components that are not required.

A macro can take the electronics from the experiment file instead of fixing them in the code. This works for every detector with a digitiser in the file, except Germanium:

```cpp
TExperimentConfiguration::SetExperimentFile(config_path + "/experiment.yaml");
...
unpackfatima->UseExperimentFile(); // TAMEX, VME or both, as listed in the file
```

| Reader | What the file decides |
| --- | --- |
| `FatimaReader` | TAMEX, VME or both, and their procids |
| `LisaReader` | FEBEX or TAMEX, the kind of timestamp, and traces |
| `BB7Reader` | FEBEX (`BB7_First` and `BB7_Second`) or VME (`BB7` with `digitiser: v775`), and the procids |
| `DegasReader` | `traces: true` or `false`, and the procid |
| `bPlastReader`, `BGOReader`, `H10MCPReader` | The procid. The digitiser must be `tamex` |
| `FimpReader`, `StefanReader` | Nothing yet. The reader stops if the file lists another digitiser than `clock_tdc` or `febex` |

Give `FatimaReader`, `LisaReader`, `BB7Reader` and `DegasReader` the input of each readout, and they keep the right one. A reader stops with a message if the file does not list its detector, or lists a readout that it or the macro does not have.

With `UseExperimentFile()`, the bPlast, BGO and MCP readers pass on the TAMEX words, and the calibration task applies the fine times. So give it the file: `calbplast->UseTamexRawInput(fine_time_file)`. To make a new fine time file, run without both calls.

AIDA, the beam monitor and the FRS have no `digitiser` in the file, so their readers have no such option.

LISA data taken without White Rabbit has `timestamp: external` in its `LISA` entry. `LisaReader` then reads the external time, and LISA-FRS matching is left out with a warning.

If LISA sends no traces, set `traces: false` in its `LISA` entry. The MWD energy is then skipped (it is 0), and hits keep their FEBEX energy. With `traces: true`, hits without a trace are left out.

LISA hits also have the detector's thickness, its angle to the beam and dE/dx (the MWD energy per um), if two files give the values:

- The mapping file can have the thickness (um) and the serial number: `board channel layer x y thickness name serial_number`. Mapping files with only a name still work, and dE/dx is then 0.
- `TLisaConfiguration::SetGeometryFile()` takes a file with the position of each layer, such as `config/lisaext/Lisa_Geometry_5x5_Versoek.txt`. Without it the angle is -1.

Two settings in the LISA setup file choose between the ways the LISA branches calculate the MWD energy and dE/dx. Both are off by default:

- `TLisaConfiguration::ReverseMWDSign()` always reverses the sign of the MWD energy. Signals of the wrong polarity then get a negative energy. Without it, every MWD energy is positive.
- `TLisaConfiguration::UseGMFiledEdX()` gain matches dE/dx with the file of `SetGMFiledEdX()`. Without it, dE/dx is the gain-matched MWD energy over the thickness.

The Shiyan setup files (`config/shiyan/lisa/general/lisa_config_v0.C` to `v2.C`) use both. The 3x3 setup files in `config/lisaext/general` use the second.

`LisaNearlineSpectra` makes dE/dx histograms when a macro calls `TLisaConfiguration::SetdEdXRange(0, 1)` (MeV/um); `SetdEdXBin()` changes the number of bins from 500. Gates on dE/dx have the type `dedx_mwd`, as in `new LisaGate("name", "dedx_mwd", config_path + "/lisa/Gates/dEdX_Gate1shiyan.txt")`. `SetdEdXLayerVsLayerByPosition()` adds each layer against the next for every detector position.

With `TLisaConfiguration::SetGeometryFile()` it also shows the laboratory angle of each detector (`Layer_Angles`). For data without White Rabbit, the `Drifts` histograms use the event number instead of the time, and `SetDriftRange()` is then in events.

`LisaFrsCorrelations` uses only events with exactly one ion between S1 and S2 and one between S2 and S4. Call its `UseMultiIonEvents()` to use the others too: a gate then passes if any of the event's ions is inside it. The `HitMap` folder shows how many ions the events have.

LISA's fast detectors (LaBr and diamond) are read by TAMEX: `digitiser: tamex` with `timestamp: none`, as in `config/lisafast/experiment.yaml`. `LisaReader` reads the TAMEX boards and `LisaFastRaw2Cal` turns them into calibrated hits. FEBEX and TAMEX can run together, with a second entry such as `LISA_FAST` for TAMEX. `LisaFastNearlineSpectra` and `LisaFastOnlineSpectra` make the spectra: energies, hit patterns, and time differences within an event and within 1.5 us. `AddDeltaTEnergyGate(779, 344)` adds an energy gate (keV) on the time differences. `AddRefLaBrForDeltaT(1)` and `AddRefDiamondForDeltaT(layer, x, y)` use one detector as the reference. The online task shows LaBr time differences only with a reference.

`LisaCal2Hit` says whether an ion reacted between S2 and S4, and in front of which LISA layer, and writes `LisaHitData`. It is off unless a macro adds it, after `FrsCal2Hit` and `LisaAna2Cal`:

```cpp
hitfrs->SelectIons(); // follow each ion from S2 to S4

const std::string lisa = std::string(c4Root_path + "/config/shiyan/lisa/");
TLisaConfiguration::SetMaterialsFile(lisa + "Atima_Materials_shiyan.txt");         // between SC21 and LISA
TLisaConfiguration::SetZCalibrationFile(lisa + "Lisa_Z_Calibration_shiyan_v0.txt"); // dE/dx to Z, with dE/dx in MeV per um
TLisaConfiguration::SetTrackingFile(lisa + "Lisa_Tracking_shiyan.txt");            // optional: only hits near the FRS track
run->AddTask(new LisaCal2Hit());
```

The velocity in front of LISA comes from ATIMA, through the [CATIMA](https://github.com/hrosiak/catima) library. Install that, then build c4Root with it:

```bash
export CATIMA_PATH=/path/to/installed/catima
cmake .. -DWITH_ATIMA=ON
```

Without the materials and Z calibration files, `LisaCal2Hit` only looks between S2 and S4, and needs no ATIMA.

See `macros/tests/example_online.C` and `macros/tests/example_lisa.C`. This needs yaml-cpp when c4Root is built.

Histograms may be monitored online using a `THttpServer` and viewed through the configured port.
