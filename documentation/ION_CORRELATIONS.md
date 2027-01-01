# Ion correlations

Use `IonCorrelationsOnline` in an online run and `IonCorrelationsNearline` in a nearline run. Each calls the corresponding standalone detector spectra implementation after an event passes the selection. A gate gets its own histogram directories, for example `IonCorrelationsNearline_164Gd_DEGAS`. Keep the ordinary detector spectra tasks in the run for the inclusive comparison.

```cpp
auto* ions = new IonCorrelationsNearline();
ions->SetGates(frsGates);
ions->CorrelateGammas("DEGAS", "FATIMA");
run->AddTask(ions);
```

Supply `FrsGate` objects that remain alive throughout the run. The initial PID path uses `FrsHitData` and `FrsGate::PassedGate`. Each matching gate receives the event once. With no gates, the task requires an FRS hit and writes an `AnyFRS` group.

```cpp
auto* decays = new IonCorrelationsNearline("AidaDecays");
decays->RequireFrs(false);
decays->CorrelateTargetStack("AIDA");
decays->CorrelateImplantBetas(std::chrono::milliseconds{600});
decays->CorrelateGammas("DEGAS");
decays->CorrelatePlastic();
run->AddTask(decays);
```

- Set the implant–beta window in units of time. The example uses three half-lives for a 200 ms isotope.
- `CorrelateImplants()` selects stopped implants. With FRS enabled, the FRS hit and implant must be in the same event. AIDA also uses the time window described below. `CorrelateImplantBetas(window)` also tracks implants and uses the beta event to fill gamma and bPlast spectra. The history starts empty at the beginning of the run. Replay assumes target timestamps are ordered across events.
- The initial beta association uses the latest preceding stopped implant in the same DSSD whose X and Y strip ranges overlap the decay, within the requested window. A newer implant outside the selected PID gate blocks an older gated implant at that position. An implant remains eligible for later decays during the window. The decay spectra count each match, and the detector spectra fill once per event and gate.
- DEGAS, FATIMA TAMEX and bPlast spectra use the hits in the selected event. This preserves detector multiplicity, internal gamma–gamma gates and any same-event reference hits used by the standalone implementation. Keep the selected-event rates distinct from live-time efficiencies.
- AIDA and BB7 provide implant and decay branches for the Target Stack selection. STEFAN provides implant hits. LISA is a future target. With `RequireFrs(false)` and no target selection, every event is eligible. This gives the same detector spectra an inclusive baseline.

## Subtracting random background

A decay detector misses some betas. The next hit at the same position is then paired with the implant even if it is noise or the decay of another ion. An ion cannot decay before it arrives, so betas seen before an implant measure how many of these random pairs to expect after it.

```cpp
decays->CorrelateImplantBetas(std::chrono::milliseconds{600});
decays->SubtractRandomBackground();
```

This adds a `RandomBackground` directory for each gate. It pairs every beta with every implant of the gate at the same position, up to one window before or after the implant.

| Histogram | Contents |
|---|---|
| `implant_beta_dt_signed` | Beta time minus implant time. Pairs below zero are random. |
| `implant_beta_dt_subtracted` | The time after an implant, minus the mirrored random part. Fit half-lives here. |
| `beta_energy_after`, `_before`, `_subtracted` | Decay energy for each side of zero, and the difference. |
| `DEGAS_energy_after`, `_before`, `_subtracted` | The same for all gamma rays in the beta event. FATIMA has its own set. |

- **Check `implant_beta_dt_signed` first.** The part below zero should be flat. If it slopes, the random betas follow the beam and the subtraction is not exact. This happens with a pulsed beam when many ions land at each position within a few half-lives, because the decays of other ions also follow the spill. A higher implant rate makes it worse.
- **These spectra do not use the latest-implant rule.** Under that rule, a new implant hides the older one, which removes long decay times more often than short ones and makes the fitted half-life too short. The spectra outside `RandomBackground` keep the latest-implant rule.
- **Daughter decays stay in.** They come after the implant, so they are not random background. Include them in the fit.
- **Errors.** The error bars include the subtracted counts. One beta can pair with several implants, so they are slightly too small when implants at one position are closer together than the window.
- **Memory.** Betas and their gamma energies are kept for one window, so a window of minutes at a high decay rate needs more memory and time.

A single event with a corrupt timestamp does not affect the stored implants or betas. Entries are removed only when both the current and the previous target event no longer need them.

## Cutting noise

Noise in the decay detector makes random pairs. The background subtraction removes them on average, but it leaves their statistical fluctuations. When noise comes in bursts, many pairs share one burst, so these fluctuations are larger than the error bars. Both cuts are off by default, and can be used separately.

```cpp
decays->PlotDecayNoise();                     // only the plots, to choose the cuts
decays->SkipNoisyStrips("noisy_strips.txt");  // skip decay hits on these strips
decays->SkipNoisyEvents(10);                  // then skip the decays of events with more than 10 decay hits
```

The 10 is only an example. **Cut the strips first.** They cost only the decays at those positions. An event limit on its own hides everything else that happens during the noise.

1. Run with `PlotDecayNoise()`. Any cut also turns these plots on. They are in `<task name>_DecayNoise`. `decay_strip_x` and `decay_strip_y` show the decay hits per strip and DSSD, after the cuts.
2. Make the list of noisy strips:

```sh
root -l -b -q 'macros/util/find_noisy_strips.C("run.root", "AidaDecays_DecayNoise", "noisy_strips.txt")'
```

3. Check the list against the plots. The macro lists strips with more than 5 times the median of the strips around them. It also lists blocks: strips with more than 20 times the median of the whole side. Real decays pile up where the beam stops, so compare the blocks with `implant_strip_xy`. The last two arguments change the 5 and the 20, and a 0 for the last one turns the blocks off.
4. Run with the list. Most noise in Y comes from pairing with noisy X strips, so judge Y again now.
5. Add an event limit only if noise is left, and choose the highest one that makes `implant_beta_dt_signed` smooth below zero.
6. Look at `skipped_time_share`. It is the share of decays that the event limit loses, for each time before or after an implant. It is filled at the end of the run. If it is not small and flat, the limit changes the shape of the decay curve and so the half-life. This happens in a pulsed beam when the skipped events are not spread evenly over spill and pause.

Example from an S100 file (89 s of beam, 5 s window):

| Cuts | 164Gd pairs before / after | `skipped_time_share` |
|---|---|---|
| None | 18,625 / 17,597 | |
| Noisy strips | 1,304 / 1,427 | 0 |
| Noisy strips, limit of 5 | 264 / 269 | 5% on average, 13% at the implant, 1% about 2 s away |
| Limit of 5 only | 2,046 / 1,763 | 25 to 32% |

The beam in this file comes in spills of about 1.3 s, every 3.3 s. Almost all implants arrive during a spill, while AIDA records only about 40% as many decay events per second then as between spills (about a third for events with at most 5 hits). Part of the reason is that c4Root drops all decays in an event with an implant word, see [Keeping AIDA decays during the spill](#keeping-aida-decays-during-the-spill). It puts waves of 3.3 s into the time spectrum, clearest with the limit of 5 only.

`skipped_time_share` does not contain this drop, because it only counts events that the limit skips. So a flat or empty `skipped_time_share` does not prove that decays just after an implant are recorded as often as later ones. Compare the decay rate in and between spills as well.

With the strips and the limit of 5, the limit loses more decays just after the implant than later. That would distort a short half-life, so correct for it or leave out the limit. The strip cut alone skips no time, but the noise it leaves comes in groups, so its error bars are too small.

- **Order.** Hits on noisy strips are removed first. The event limit counts the hits that are left.
- **Every pair is affected.** Skipped decays are left out of all the spectra of this task and of the ion table, before and after the implant alike. The implants stay. Other tasks do not change.
- **`skipped_time_share` is a lower limit.** It counts the time from the first to the last decay hit of a skipped event, plus the AIDA event window on each side. Events that `HugeThreshold` or `PulserThreshold` already removed are not in it.
- **What it costs.** A real decay in a skipped event is lost, and so are the decays of ions on noisy strips. At the end of the run the task reports how many events, hits and stopped implants this concerns. Correct for this in an absolute decay rate.
- **The strip file** has the format of `AIDA_strips.txt`: DSSD, X or Y, strip, and -1 to skip the strip. Energy thresholds in the file are not used here. To remove a strip from every AIDA spectrum, put it in `AIDA_strips.txt` instead.

## Keeping AIDA decays during the spill

By default c4Root drops every AIDA decay in an event that has an implant word. During a spill, AIDA hits follow each other so closely that they merge into long events, about 0.5 ms on average in the S100 file. One implant word then costs all the decays of that time. To drop only the decays close to an implant word, add a time in ns to the `Analysis` section of `AIDA.txt`:

```
- ImplantVeto: 50000
```

Without this line nothing changes. It applies to every task that uses AIDA decays, in online and nearline runs.

- **What is dropped.** Every decay word within this time before or after any implant word of the same event, also when the implant word is noise or gives no implant hit. AIDA reads the channels of a chip one after the other, so a word has a corrected and a raw time. The veto covers both.
- **`HugeThreshold` and `PulserThreshold`** apply to each part of such an event, split where no front and back signal can match across the gap. In events without an implant word they still apply to the whole event. **`HugeThreshold` limits the gain**, see the table. A higher value keeps more, but front-back matching then takes longer. That time has not been measured.
- **The end of the run** reports how many decay words were kept in these events, and how many of those were then lost to `HugeThreshold` or `PulserThreshold`.
- **`SkipNoisyEvents` counts a whole event.** Long events have many decay hits, so a low limit removes nearly all the decays that this option keeps. In the S100 file, a limit of 5 left 269 / 276 pairs before / after 164Gd implants at 10 µs, and 264 / 269 without the option.
- **Gammas are matched by event.** In a long event, a gamma can be up to the length of that event away from the beta, and can belong to the implant. Compare the gamma spectra with and without the option.
- **Pauses in the AIDA readout stay lost.** This option cannot bring back what AIDA did not record.

Results for the S100 file (`HugeThreshold` 400, noisy strips cut, 5 s window, no event limit):

| `ImplantVeto` | Decay words kept in events with an implant word | Kept and not over a threshold | Spill time still lost in c4Root (calculated) | 164Gd pairs before / after |
|---|---|---|---|---|
| Not set | 0 | 0 | 52% | 1,304 / 1,427 |
| 10 µs | 74% | 27% | 36% | 2,031 / 2,354 |
| 20 µs | 66% | 24% | 38% | 1,929 / 2,252 |
| 50 µs | 52% | 19% | 44% | 1,756 / 2,028 |

- **Choosing the time.** After an implant word, the rate of decay words stays raised for 40 to 50 µs. A shorter veto keeps more decays, but also more signals caused by the implant itself.
- **Noise comes back too.** Most of the added hits are probably noise in the spill, and `implant_beta_dt_signed` becomes less smooth below zero. None of the three ions tested (164Gd, 166Tb, 167Tb) showed a signal above 2 sigma, with or without the option. Compare both before using it for a result.

## Using only decays between spills

During a spill there is more noise, and AIDA and c4Root lose many decays. Both change the decay curve. This option leaves the spills out. It is off by default, and needs an implant–beta window of several spill periods.

```cpp
decays->CorrelateImplantBetas(std::chrono::seconds{30});
decays->UseDecaysBetweenSpills();
```

- **Finding the spills.** The stopped implants mark them, so no trigger is needed. Everything from 0.1 s before the first implant of a spill to 0.3 s after the last one is left out. To change these times: `UseDecaysBetweenSpills(std::chrono::milliseconds{200}, std::chrono::milliseconds{500})`.
- **The same time before and after.** A beta 5 s after an implant counts only if 5 s before that implant is also between spills, and the other way round. Both sides then have equal time, so `SubtractRandomBackground()` still works. The option turns it on.
- **Outside the recorded data counts as left out.** This is the time before the start and after the end of the run, and any gap of more than 5 s without a hit in the decay detector.

Two histograms are added to `RandomBackground`:

| Histogram | Contents |
|---|---|
| `open_implants` | The number of implants for which this time counts. It goes up and down with the spill period. |
| `decays_per_implant` | `implant_beta_dt_subtracted` divided by `open_implants`. |

**Fit half-lives to `decays_per_implant`**, not to `implant_beta_dt_subtracted`, which now has gaps. Its bins are empty where fewer than a tenth of the implants count, and a ROOT fit skips them. The integral of the fitted curve, divided by the bin width, is the number of decays seen per implant.

**With few decays, use wider bins first.** A bin without any pair has an error of 0, and a ROOT fit skips it although it was open. The fit then uses only the bins that happened to have a pair, which distorts the half-life. Call `Rebin` with the same number on `implant_beta_dt_signed`, `implant_beta_dt_subtracted` and `open_implants`, until no open bin of `implant_beta_dt_signed` is empty. Then divide `implant_beta_dt_subtracted` by `open_implants`, and leave out the bins with few open implants.

- **Short half-lives cannot be measured this way.** With spills of 1.3 s every 3.3 s, nothing is left in the first 0.85 s or so after an implant, nor around 3.3 s, 6.6 s and so on. If nothing at all is left, the task warns at the end of the run.
- **Decays of other ions still follow the spill.** They fade during the pause, so the random background is not quite flat and a small wave can stay. Look for it below zero in `implant_beta_dt_signed`, divided by `open_implants`. Many ions per position make it worse.
- **Few implants per spill.** If implants in a spill are more than 0.4 s apart, the time in between counts as a pause. Use longer times then. A single stray implant in a pause costs 0.4 s and nothing more.
- **Adding files.** `hadd` adds `open_implants` correctly but not `decays_per_implant`. Divide again after adding, or use the ion table.
- **Ion table.** Only the betas that count are saved. The columns `open_from` and `open_to` give the times that count for each ion, and `gate_ion_table.C` makes the same two histograms from them.
- **Gamma and bPlast spectra outside `RandomBackground`** are filled as soon as a beta arrives, so they only leave out the spill and the time after it. They cannot know that a spill is about to start, and do not look at the time before the implant.
- **Online**, the implant–beta spectra appear one window after the implant.

In a simulated beam with spills like those of S100 and a true half-life of 2 s, using all decays gave 2.14 ± 0.01 s, and only decays between spills 1.98 ± 0.02 s. The simulation loses 60% of the decays in a spill.

In the S100 file (89 s of beam, 30 s window, noisy strips cut), the option finds all 23 spills and keeps 50.7 s. The large 3.3 s waves below zero are gone. With the strip cut alone, a wave of up to about 25% is left near the spills, and with a limit of 5 as well it is flat within the errors. One file is too little to show a clear decay signal for the ions tried (167Tb, 166Tb, 164Gd, 162Eu and 165Gd). Run time and memory do not change.

## Trying new gates without the raw data

A histogram cannot be gated again after it is filled. `SaveIonTable` therefore also saves the ions themselves: every stopped ion, with its identification and the betas and gammas matched to it. A new gate can then be applied to this small file in seconds.

```cpp
decays->CorrelateImplantBetas(std::chrono::milliseconds{600});
decays->CorrelateGammas("DEGAS");
decays->SaveIonTable("ions_0001.root");
```

This works in a nearline run and needs `CorrelateImplantBetas`. For an online run, see [Trying new gates while the beam is on](#trying-new-gates-while-the-beam-is-on). The histograms of the task do not change. The table holds all ions, also those outside the gates given to the task, so no gate is needed to make one.

### Apply gate files

```sh
root -l -b -q 'macros/util/gate_ion_table.C("ions_*.root", "166Tb.root,162Eu.root", "gated.root")'
```

This adds up all the matching tables and makes one folder per gate, named after the gate file. The histograms have the same names, bins and contents as those of `IonCorrelations` with `SubtractRandomBackground()`. The gates are ordinary `FrsGate` files. The macro stops if a file has none of the cuts that `FrsGate::PassedGate` uses, because every ion would pass.

### Draw a gate

`root -l ions_0001.root macros/util/draw_frs_gate.C` draws and saves gate files. See [FRS_GATES.md](FRS_GATES.md).

To look at the decays of an ion without saving a gate first, open a table with `root -l ions_0001.root`, then:

```cpp
Ions->Draw("z41:aoq_s2s4>>pid(500,2.2,2.8,500,50,75)", "frs_hits==1", "colz");
// View > Toolbar > scissors: click around the ion and double-click to close the cut. Then:
auto* tb166 = (TCutG*)gROOT->GetListOfSpecials()->FindObject("CUTG");
tb166->SetName("tb166");

Ions->Draw("beta_dt", "tb166 && beta_latest");                              // decay time
Ions->Draw("degas_energy>>g(3000,0,3000)", "tb166 && degas_dt>0");          // gammas after the ion
Ions->Draw("degas_energy>>h(3000,0,3000)", "tb166*((degas_dt>0)-(degas_dt<0))"); // random background subtracted

TFile gate("166Tb.root", "NEW"); // save it as a gate file for c4Root
tb166->Write("cut_Z41_AoQs2s4");
gate.Close();
```

Plot Z41 against A/Q in this order, so that the axes match what `FrsGate` expects.

Older gate files have other cut names (`cut_Z_AoQ`, `cut_Z_Z2`, ...), which `FrsGate` skips with a warning, so every ion passes. `macros/util/rename_frs_gate_cuts.C` copies those cuts to the current names and swaps the axes where needed.

### Columns of `Ions`

| Column | Contents |
|---|---|
| `frs_hits` | FRS hits that fit this ion. The identification is filled only when it is 1, and is not a number (NaN) otherwise. |
| `z21`, `z41`, `z42`, `aoq_s1s2`, `aoq_s2s4`, `x2`, `x4`, `dEdeg_z41`, `sci42E` | Identification from `FrsHitData`. |
| `z41_driftcorr`, `aoq_s2s4_driftcorr` | Drift-corrected identification. |
| `time`, `dssd`, `x`, `y`, `energy` | Implant time [ns], layer, strips and energy. |
| `window` | Implant–beta window [s]. |
| `beta_dt`, `beta_energy` | List of all betas at this position within one window before or after the ion. The time is beta minus ion [s], so below zero is random background. |
| `beta_latest` | 1 if this ion is the latest one before the beta. This is the rule of `implant_beta_dt`. |
| `open_from`, `open_to` | Only with `UseDecaysBetweenSpills()`: start and end [s] of each part of the window that counts, before and after the ion. |
| `degas_energy`, `degas_dt`, `degas_beta` | List of the gammas seen with those betas: energy, time of the beta, and which beta. FATIMA has its own set. |

### Limits

- The window, the position match and the calibrations are fixed when the table is made. A shorter time range can be selected with `beta_dt`. A longer one needs the raw data.
- BB7 with several FRS hits in one event: the task accepts the implant if any hit passes the gate, and the table leaves the ion unidentified. AIDA ions with several FRS hits in the time window are rejected by both.
- bPlast is not in the table, and neither are the full DEGAS and FATIMA spectra, such as gamma–gamma.
- An existing file with the same name is replaced.

## Trying new gates while the beam is on

An online run can save its ions too, as a series of small ion tables in one folder. A second program applies gates to them and shows the spectra in the browser. A new gate then counts all the ions in the folder, also those from before you drew it. The online run is not stopped, restarted or changed.

**1. In the online macro**, give the task a folder:

```cpp
auto* decays = new IonCorrelationsOnline("LiveDecays");
decays->CorrelateTargetStack("AIDA");
decays->CorrelateImplantBetas(std::chrono::seconds{5});
decays->CorrelateGammas("DEGAS");
decays->SaveLiveIonTable("/path/to/live_ions");
run->AddTask(decays);
```

**2. In a second terminal**, with `config.sh` loaded, start the gate program with that folder and a folder for your gates:

```sh
mkdir -p my_gates
root -l '/path/to/c4Root/macros/util/live_ion_gates.C("/path/to/live_ions", "my_gates")'
```

It prints the address of the web page, at port 6970. Until the first table arrives, it says that it is waiting. Spectra that are open on the page refresh every 5 s. As with an online run, anyone who can reach this computer over the network can see the page, but not change anything. Each gate has a folder there with the same histograms as `gate_ion_table.C`. `live_ion_gates.C("...", "my_gates", 5000)` uses another port.

**3. In a third terminal**, draw a gate on the ions so far:

```sh
cd my_gates
root -l '/path/to/c4Root/macros/util/draw_frs_gate.C("/path/to/live_ions/ions_*.root")'
```

A few seconds after you save it, the gate appears on the web page. A gate that you draw again starts again with all the ions, and a gate file that you delete disappears.

Stop the gate program with Ctrl-C and then `.q`. To keep the spectra, run `gate_ion_table.C` on the folder.

### What to expect

- **Delay.** An ion appears after its implant–beta window has passed, plus up to 30 s until the next table is saved.
- **Size.** The folder holds at most 1000 MB, and then the oldest tables are deleted. At the rate of the S100 file that is about 2 hours, or 12 hours with the noisy strips cut, because noise fills the tables. `SkipNoisyStrips` is therefore worth using here. To change the size and the time between tables: `SaveLiveIonTable(folder, 5000, std::chrono::seconds{10})`.
- **Time for a new gate.** About 15 s for each hour of beam at the S100 rate, calculated from 23 µs per ion. The spectra fill while you watch.
- **Gates can cover different times.** Once old tables are deleted, a new gate has fewer ions than one that has been open for longer.
- **Only the recent part.** A fourth argument leaves out everything saved more than that many minutes before the start: `live_ion_gates.C("...", "my_gates", 6970, 60)`.
- **After a change of the beam or the calibration**, use a new folder or the fourth argument. The program cannot see such a change. It does leave out runs whose window or detectors differ from the latest run.
- **One folder per task.** Two tasks or runs that save to the same folder count their ions twice. The program warns about it.

### Effect on the online run

- **The run does not wait for the disk.** Tables are made in memory and written by a separate thread. If the disk is full, slow or gone, the run goes on, warns, and reports at the end how many ions are missing from the tables. At the end of the run it waits at most 10 s for the disk.
- **If the folder cannot be used at the start**, the run starts without the table and prints an error.
- **Time.** The task has to pair every beta with every implant in the window, as for `SubtractRandomBackground()`. With made-up events at the rates of an S100 spill (540 ions and 45,000 decay hits per second) and a 5 s window, pairing took 5% of one processor core and saving the ions 1%. Saving one table took about 3 ms, and the first one of a run up to 65 ms. A longer window or more noise costs more.
- **Noise.** An ion with more than 5000 betas in its window is left out of the tables, to limit the memory. The number is reported at the end. Use `SkipNoisyStrips` if it is not small.

### Tested on S100

On the S100 file (89 s of beam, 5 s window, DEGAS gammas, random background subtracted), played as fast as possible through an online macro:

- Five gates, four of them added during or after the run, gave the same spectra as the online task itself, in every bin of the 11 spectra compared for each gate.
- All 15,524 stopped implants were saved, in 11.7 MB, or 2 MB with the noisy strips cut. Saving them made no measurable difference to the run time (208.5 s against 208.4 s).

It has not been used with a live data stream yet. The full and the frozen disk were tested with made-up events only.


## FRS-tagged AIDA Target Stack

`CorrelateTargetStack("AIDA")` with `CorrelateImplants()` or `CorrelateImplantBetas(window)` and FRS enabled uses `FRS_AIDA_WR` from the experiment's `correlations.dat`. Configure that file with `TCorrelationsConfiguration::SetCorrelationsFile` before task initialization. The window is in ns and is applied to `t_AIDA − t_FRS` with exclusive endpoints, as in the legacy tasks. S100 uses 10000–20000 ns.

The task requires a single FRS hit within the window for each entry in `AidaImplantHits` and applies the PID gates to that FRS hit. In each `DSSD<n>` directory, `target_hit_energy`, `target_hit_strip_xy` and `target_hit_pos_xy` include all matched hits. An ion crossing several planes can contribute a hit in each plane. The `implant_*` plots use AIDA's `Stopped` flag, which identifies the deepest reconstructed hit with upstream activity. Establishing punch-through requires downstream detector information.

The task reports stopped implants with zero or multiple FRS matches. Implant-selected gamma and bPlast spectra use stopped implants. In implant–beta mode the history records stopped implants and their PID tags for association with later beta hits. `RequireFrs(false)` uses AIDA without this timing or PID requirement.

For comparison, `macros/tests/s100_tests.C` adds the legacy and new online tasks side by side when FRS and AIDA are enabled. In `IonCorrelationsOnline_<gate>/DSSD<n>`, compare the entries in `implant_energy` and the bins in `implant_pos_xy` and `implant_strip_xy` against the legacy stopped-implant outputs and the inclusive plots in AIDA. Use the same gate predicates when comparing counts. For the legacy online stopped-energy and position spectra, a Z41–AoQ-only gate provides that comparison. The legacy online task's stopped-implant counter uses the full gate. Mixed-PID or multiple-hit events can differ because the legacy task always uses the first FRS hit. Compare the energy distributions at common binning.

## Histogram coverage before retiring existing tasks

“Shared fill” means identical histogram booking and filling to the corresponding ungated detector task, using only accepted events. The remaining rows identify existing outputs to retain until their selection and histogram contents are reproduced. “Inclusive” here means without the cross-subsystem gate. Detector-internal gates, such as a prompt flash cut, can still apply.

| Correlated spectra or diagnostics | Inclusive comparison | Coverage |
|---|---|---|
| DEGAS crystal and summed energies, energy vs crystal and run time, hit patterns, multiplicity, crystal-reference timing, gamma–gamma and SC41 spectra | `DegasOnlineSpectra` / `DegasNearlineSpectra` | Shared fill for FRS-tagged, implant-tagged and matched-beta events. Keep the legacy off-spill AIDA and bPlast selections and BB7 decay-only selection for direct comparisons. |
| FATIMA TAMEX energy and ToT, hit patterns, multiplicity, timing, energy drift, SC41 and gamma–gamma spectra | `FatimaOnlineSpectra` / `FatimaNearlineSpectra` | Shared fill. Keep the old AIDA–FATIMA decay-gated detector and multiplicity plots, decay-energy vs gamma-energy and SCI41 timing/anticoincidence until their exact selections are accounted for. |
| bPlast fast and slow ToT, fast vs slow ToT, hit patterns, timing and rates | `bPlastOnlineSpectra` / `bPlastNearlineSpectra` | Shared fill for the event selected by FRS, implant or beta. The old FRS charge vs bPlast ToT matrix needs both inputs. |
| Target Stack energy and position, decay energy | AIDA, BB7 and STEFAN detector spectra where available | FRS-tagged AIDA has per-DSSD energy, strip and physical position spectra for all hits and for stopped implants. Matched decay energy is available for AIDA or BB7. Retain legacy implant dead time, gate counters, FRS–implant time and position vs FRS tracking. Compare all-hit and stopped selections with the legacy gate predicates before retiring their plots. |
| Implant-to-beta elapsed time | All matched implant–beta candidates with no PID gate, using the same association | New `implant_beta_dt` in seconds. Keep the original beta-decay task for its candidate ranking, decay-to-gamma timing and background/subtracted gamma spectrum. |
| FRS PID after gamma energy or timing selection, and PID inside the ion gate | `FrsOnlineSpectra` / `FrsNearlineSpectra` PID plots | Retain the existing forward and reverse PID plots, including charge vs AoQ, tracking coordinates vs AoQ, charge–charge, energy loss and SCI42 energy where booked. |
| Legacy FRS–gamma prompt and delayed spectra, long-window energy–energy matrices, energy vs FRS/SC41 time, energy-gated time, multiplicity splits and post-window hit pattern | DEGAS/FATIMA standalone energy, time, multiplicity and gamma–gamma plots | Same-event fills exist. Keep the reference-specific windows and plots in the original FRS–DEGAS and FRS–FATIMA tasks. |
| FATIMA start–stop time and time vs energy with a DEGAS energy gate | `FatimaTimingAnalysisSummed` | Keep `FatimaTimingAnalysisSummedDegasGated`. Its DEGAS cascade condition is independent of the ion gate. |
| DEGAS energy surviving or rejected by BGO, BGO energy/time, BGO–DEGAS time differences | Combined inclusive DEGAS energy and the BGO singles from the diagnostics | Keep `DegasBGOOnlineSpectra` / `DegasBGONearlineSpectra` and the veto in `DegasCal2Anl`. |
| Pairwise WR differences, trigger-specific WR differences, subsystem intervals, and delayed/undelayed Time Machine spectra and matrices | Ungated trigger distributions, per-subsystem WR intervals and Time Machine singles from the same diagnostic tasks | Retained as separate online/nearline correlation diagnostics. Cross-subsystem time differences require the pair. |
| FATIMA VME spectra, lifetime and gamma matrices with FRS gates | `FatimaVmeOnlineSpectra` / `FatimaVmeNearlineSpectra` | VME singles exist. The former FRS task was outside the build. Its histogram identifiers below record the gate and start–stop variants. |
| LISA layer/channel energy and position with FRS gates, MUSIC–LISA and tracking matrices, WR/trigger plots | LISA and FRS standalone spectra | Keep LISA–FRS analysis. |
| FRS-gated MCP timing, position and maps | `H10MCPOnlineSpectra` / `H10MCPNearlineSpectra` | The former FRS task was outside the build. Its histogram identifiers are recorded below. |

Before removing any legacy correlation task, compare the selected events and histogram bins using the same data, gates and timing settings. An identical plot from standalone spectra establishes an inclusive baseline. Plots with quantities from both subsystems require both inputs even in their loosest selection.

## Legacy histogram identifiers

This index lists histogram members booked or filled in the correlation sources, including diagnostics and historical entries for removed tasks. One member can represent many per-gate, per-detector or per-trigger histograms. Use the coverage table above to identify the inclusive baseline and the legacy producer to retain.

<details>
<summary>AidaBplastCorrelations (removed, previously outside the build) (7 member identifiers)</summary>

`h1_bplast_abs_time`, `h1_bplast_fastToT`, `h1_bplast_fast_hitpatterns`, `h1_bplast_rel_time`, `h1_bplast_slowToT`, `h1_bplast_slow_hitpatterns`, `h2_bplast_slowToT_vs_fastToT`

</details>

<details>
<summary>AidaDegasCorrelations (2 member identifiers)</summary>

`h1_aida_degas_energy`, `h1_aida_degas_energy_time`

</details>

<details>
<summary>AidaFatimaCorrelations (9 member identifiers)</summary>

`h1_decay_e`, `h1_fatima_energy_anticoincidence_SCI41`, `h1_fatima_energy_decay_a_vary`, `h1_fatima_energy_decay_gated`, `h1_fatima_energy_decay_gated_mult2`, `h1_fatima_time_differences_SCI41_dt_detector`, `h1_fatima_time_differences_energy_SCI41_dt`, `h1_fatima_time_differences_energy_SCI41_gated`, `h1_implant_e`

</details>

<details>
<summary>AidaGermaniumCorrelations (2 member identifiers)</summary>

`h1_aida_germanium_energy`, `h1_aida_germanium_energy_time`

</details>

<details>
<summary>FrsAidaCorrelations (25 member identifiers)</summary>

`h1_AidaImplant_Deadtime`, `h1_AidaImplant_FRS_Z1Z2x2AoQgates_e`, `h1_AidaImplant_FRS_Z1Z2x2AoQgates_e_stopped`, `h1_AidaImplant_FRS_Z1Z2x4AoQgates_e`, `h1_AidaImplant_FRS_Z1Z2x4AoQgates_e_stopped`, `h1_AidaImplant_FRS_ZAoQgate_e`, `h1_AidaImplant_FRS_ZAoQgate_e_stopped`, `h1_AidaImplant_FRS_dT`, `h2_AidaImplant_FRS_Z1Z2gate_position`, `h2_AidaImplant_FRS_Z1Z2gate_position_stopped`, `h2_AidaImplant_FRS_Z1Z2gate_strip_xy`, `h2_AidaImplant_FRS_Z1Z2gate_strip_xy_stopped`, `h2_AidaImplant_FRS_Z1Z2x2AoQgates_position`, `h2_AidaImplant_FRS_Z1Z2x2AoQgates_position_stopped`, `h2_AidaImplant_FRS_Z1Z2x2AoQgates_strip_xy`, `h2_AidaImplant_FRS_Z1Z2x2AoQgates_strip_xy_stopped`, `h2_AidaImplant_FRS_Z1Z2x4AoQgates_position`, `h2_AidaImplant_FRS_Z1Z2x4AoQgates_position_stopped`, `h2_AidaImplant_FRS_Z1Z2x4AoQgates_strip_xy`, `h2_AidaImplant_FRS_Z1Z2x4AoQgates_strip_xy_stopped`, `h2_AidaImplant_FRS_ZAoQgate_position`, `h2_AidaImplant_FRS_ZAoQgate_position_stopped`, `h2_AidaImplant_FRS_ZAoQgate_strip_xy`, `h2_AidaImplant_FRS_ZAoQgate_strip_xy_stopped`, `h2_AidaImplant_FRS_x_vs_x4`

</details>

<details>
<summary>FrsBplastCorrelations (removed, previously outside the build) (1 member identifiers)</summary>

`h2_Z_vs_slowToT`

</details>

<details>
<summary>FrsDegasCorrelations (19 member identifiers)</summary>

`h1_degas_energy_promptflash_cut`, `h1_degas_energy_promptflash_cut_energy_gated`, `h1_degas_energy_promptflash_cut_long`, `h1_degas_energy_promptflash_cut_long_energy_gated`, `h1_degas_energy_promptflash_cut_mhtdc_gated`, `h1_degas_tsci41_energy_gated`, `h1_degas_twr_sci41_energy_gated`, `h1_ge_time_ref_frs_wr`, `h2_degas_energy_energy_promptflash_cut`, `h2_degas_energy_energy_promptflash_cut_long`, `h2_degas_energy_vs_sci41_wr_long`, `h2_degas_energy_vs_tsci41`, `h2_frs_Z_vs_AoQ_gated`, `h2_frs_Z_vs_Z2_gated`, `h2_frs_Z_vs_dEdeg_gated`, `h2_frs_Z_vs_sci42E_gated`, `h2_frs_x2_vs_AoQ_gated`, `h2_frs_x4_vs_AoQ_gated`, `histograms`

</details>

<details>
<summary>FrsDegasCorrelationsNearline (25 member identifiers)</summary>

`h1_degas_energy_promptflash_cut`, `h1_degas_energy_promptflash_cut_energy_gated`, `h1_degas_energy_promptflash_cut_long`, `h1_degas_energy_promptflash_cut_long_energy_gated`, `h1_degas_hitpattern_post6us`, `h1_degas_tsci41_energy_gated`, `h1_degas_twr_sci41_energy_gated`, `h2_degas_energy_energy_promptflash_cut`, `h2_degas_energy_energy_promptflash_cut_long`, `h2_degas_energy_vs_sci41_wr_long`, `h2_degas_energy_vs_tsci41`, `h2_frs_Z_vs_AoQ_gated`, `h2_frs_Z_vs_AoQ_reverse_gated`, `h2_frs_Z_vs_AoQ_reverse_wr_gated`, `h2_frs_Z_vs_Z2_gated`, `h2_frs_Z_vs_Z2_reverse_gated`, `h2_frs_Z_vs_Z2_reverse_wr_gated`, `h2_frs_Z_vs_dEdeg_gated`, `h2_frs_Z_vs_sci42E_gated`, `h2_frs_x2_vs_AoQ_gated`, `h2_frs_x2_vs_AoQ_reverse_gated`, `h2_frs_x2_vs_AoQ_reverse_wr_gated`, `h2_frs_x4_vs_AoQ_gated`, `h2_frs_x4_vs_AoQ_reverse_gated`, `h2_frs_x4_vs_AoQ_reverse_wr_gated`

</details>

<details>
<summary>FrsFatimaCorrelations (39 member identifiers)</summary>

`h1_fatima_energy_promptflash_cut`, `h1_fatima_energy_promptflash_cut_energy_gated`, `h1_fatima_energy_promptflash_cut_long`, `h1_fatima_energy_promptflash_cut_long_energy_gated`, `h1_fatima_energy_promptflash_cut_long_mult1`, `h1_fatima_energy_promptflash_cut_long_mult2`, `h1_fatima_energy_promptflash_cut_long_mult3`, `h1_fatima_energy_promptflash_cut_long_mult4p`, `h1_fatima_energy_promptflash_cut_mult1`, `h1_fatima_energy_promptflash_cut_mult2`, `h1_fatima_energy_promptflash_cut_mult3`, `h1_fatima_energy_promptflash_cut_mult4p`, `h1_fatima_sci41_energy`, `h1_fatima_sci41_hits`, `h1_fatima_tsci41_energy_gated`, `h1_fatima_twr_sci41_energy_gated`, `h2_fatima_energy_energy_promptflash_cut`, `h2_fatima_energy_energy_promptflash_cut_long`, `h2_fatima_energy_gated_energy_vs_dt_prompt_flash_cut`, `h2_fatima_energy_gated_energy_vs_dt_prompt_flash_cut_long`, `h2_fatima_energy_vs_sci41_mult1`, `h2_fatima_energy_vs_sci41_mult2`, `h2_fatima_energy_vs_sci41_mult3`, `h2_fatima_energy_vs_sci41_mult4p`, `h2_fatima_energy_vs_sci41_wr_long`, `h2_fatima_energy_vs_sci41_wr_long_mult1`, `h2_fatima_energy_vs_sci41_wr_long_mult2`, `h2_fatima_energy_vs_sci41_wr_long_mult3`, `h2_fatima_energy_vs_sci41_wr_long_mult4p`, `h2_fatima_energy_vs_tsci41`, `h2_fatima_multiplicity_vs_sci41_wr_long`, `h2_fatima_multiplicity_vs_tsci41`, `h2_frs_Z_vs_AoQ_gated`, `h2_frs_Z_vs_Z2_gated`, `h2_frs_Z_vs_dEdeg_gated`, `h2_frs_Z_vs_sci42E_gated`, `h2_frs_x2_vs_AoQ_gated`, `h2_frs_x4_vs_AoQ_gated`, `histograms`

</details>

<details>
<summary>FrsFatimaCorrelationsNearline (38 member identifiers)</summary>

`h1_fatima_energy_promptflash_cut`, `h1_fatima_energy_promptflash_cut_energy_gated`, `h1_fatima_energy_promptflash_cut_long`, `h1_fatima_energy_promptflash_cut_long_energy_gated`, `h1_fatima_energy_promptflash_cut_long_mult1`, `h1_fatima_energy_promptflash_cut_long_mult2`, `h1_fatima_energy_promptflash_cut_long_mult3`, `h1_fatima_energy_promptflash_cut_long_mult4p`, `h1_fatima_energy_promptflash_cut_mult1`, `h1_fatima_energy_promptflash_cut_mult2`, `h1_fatima_energy_promptflash_cut_mult3`, `h1_fatima_energy_promptflash_cut_mult4p`, `h1_fatima_sci41_energy`, `h1_fatima_sci41_hits`, `h1_fatima_tsci41_energy_gated`, `h1_fatima_twr_sci41_energy_gated`, `h2_fatima_energy_energy_promptflash_cut`, `h2_fatima_energy_energy_promptflash_cut_long`, `h2_fatima_energy_gated_energy_vs_dt_prompt_flash_cut`, `h2_fatima_energy_gated_energy_vs_dt_prompt_flash_cut_long`, `h2_fatima_energy_vs_sci41_mult1`, `h2_fatima_energy_vs_sci41_mult2`, `h2_fatima_energy_vs_sci41_mult3`, `h2_fatima_energy_vs_sci41_mult4p`, `h2_fatima_energy_vs_sci41_wr_long`, `h2_fatima_energy_vs_sci41_wr_long_mult1`, `h2_fatima_energy_vs_sci41_wr_long_mult2`, `h2_fatima_energy_vs_sci41_wr_long_mult3`, `h2_fatima_energy_vs_sci41_wr_long_mult4p`, `h2_fatima_energy_vs_tsci41`, `h2_fatima_multiplicity_vs_sci41_wr_long`, `h2_fatima_multiplicity_vs_tsci41`, `h2_frs_Z_vs_AoQ_gated`, `h2_frs_Z_vs_Z2_gated`, `h2_frs_Z_vs_dEdeg_gated`, `h2_frs_Z_vs_sci42E_gated`, `h2_frs_x2_vs_AoQ_gated`, `h2_frs_x4_vs_AoQ_gated`

</details>

<details>
<summary>FrsFatimaVmeCorrelations (removed, previously outside the build) (21 member identifiers)</summary>

`h1_FRS_FatVME_E_Z1Z2x2AoQgate`, `h1_FRS_FatVME_E_Z1Z2x4AoQgate`, `h1_FRS_FatVME_E_ZAoQgate`, `h1_FRS_FatVME_LT1_start_stop`, `h1_FRS_FatVME_LT1_start_stop_ns`, `h1_FRS_FatVME_LT1_stop_start`, `h1_FRS_FatVME_LT1_stop_start_ns`, `h1_FRS_FatVME_LT2_start_stop`, `h1_FRS_FatVME_LT2_start_stop_ns`, `h1_FRS_FatVME_LT2_stop_start`, `h1_FRS_FatVME_LT2_stop_start_ns`, `h1_FRS_FatVME_LT3_start_stop`, `h1_FRS_FatVME_LT3_start_stop_ns`, `h1_FRS_FatVME_LT3_stop_start`, `h1_FRS_FatVME_LT3_stop_start_ns`, `h2_FRS_FatVME_E1vsE2_Z1Z2x2AoQgate`, `h2_FRS_FatVME_E1vsE2_Z1Z2x4AoQgate`, `h2_FRS_FatVME_E1vsE2_ZAoQgate`, `h2_FRS_FatVME_EvsT_Z1Z2x2AoQgate`, `h2_FRS_FatVME_EvsT_Z1Z2x4AoQgate`, `h2_FRS_FatVME_EvsT_ZAoQgate`

</details>

<details>
<summary>FrsGermaniumCorrelations (19 member identifiers)</summary>

`h1_ge_time_ref_frs_wr`, `h1_germanium_energy_promptflash_cut`, `h1_germanium_energy_promptflash_cut_energy_gated`, `h1_germanium_energy_promptflash_cut_long`, `h1_germanium_energy_promptflash_cut_long_energy_gated`, `h1_germanium_energy_promptflash_cut_mhtdc_gated`, `h1_germanium_tsci41_energy_gated`, `h1_germanium_twr_sci41_energy_gated`, `h2_frs_Z_vs_AoQ_gated`, `h2_frs_Z_vs_Z2_gated`, `h2_frs_Z_vs_dEdeg_gated`, `h2_frs_Z_vs_sci42E_gated`, `h2_frs_x2_vs_AoQ_gated`, `h2_frs_x4_vs_AoQ_gated`, `h2_germanium_energy_energy_promptflash_cut`, `h2_germanium_energy_energy_promptflash_cut_long`, `h2_germanium_energy_vs_sci41_wr_long`, `h2_germanium_energy_vs_tsci41`, `histograms`

</details>

<details>
<summary>FrsGermaniumCorrelationsNearline (25 member identifiers)</summary>

`h1_germanium_energy_promptflash_cut`, `h1_germanium_energy_promptflash_cut_energy_gated`, `h1_germanium_energy_promptflash_cut_long`, `h1_germanium_energy_promptflash_cut_long_energy_gated`, `h1_germanium_hitpattern_post6us`, `h1_germanium_tsci41_energy_gated`, `h1_germanium_twr_sci41_energy_gated`, `h2_frs_Z_vs_AoQ_gated`, `h2_frs_Z_vs_AoQ_reverse_gated`, `h2_frs_Z_vs_AoQ_reverse_wr_gated`, `h2_frs_Z_vs_Z2_gated`, `h2_frs_Z_vs_Z2_reverse_gated`, `h2_frs_Z_vs_Z2_reverse_wr_gated`, `h2_frs_Z_vs_dEdeg_gated`, `h2_frs_Z_vs_sci42E_gated`, `h2_frs_x2_vs_AoQ_gated`, `h2_frs_x2_vs_AoQ_reverse_gated`, `h2_frs_x2_vs_AoQ_reverse_wr_gated`, `h2_frs_x4_vs_AoQ_gated`, `h2_frs_x4_vs_AoQ_reverse_gated`, `h2_frs_x4_vs_AoQ_reverse_wr_gated`, `h2_germanium_energy_energy_promptflash_cut`, `h2_germanium_energy_energy_promptflash_cut_long`, `h2_germanium_energy_vs_sci41_wr_long`, `h2_germanium_energy_vs_tsci41`

</details>

<details>
<summary>FrsMCPCorrelations (removed, previously outside the build) (2 member identifiers)</summary>

`h1_test_histogram_FRSGated`, `histogram2_FRSGated`

</details>

<details>
<summary>LisaFrsCorrelations (76 member identifiers)</summary>

`h1_LISA_energy_LISA_s1s2_gated`, `h1_LISA_energy_LISA_s1s2_gated_M5`, `h1_LISA_energy_LISA_s1s2s4_gated`, `h1_LISA_energy_LISA_s1s2s4_gated_M5`, `h1_LISA_energy_MWD_LISA_s1s2_gated`, `h1_LISA_energy_MWD_LISA_s1s2_gated_M5`, `h1_LISA_energy_MWD_LISA_s1s2s4_gated`, `h1_LISA_energy_MWD_LISA_s1s2s4_gated_M5`, `h1_LISA_energy_MWD_s1s2_gated`, `h1_LISA_energy_MWD_s1s2s4_gated`, `h1_LISA_energy_MWD_xy_LISA_s1s2_gated`, `h1_LISA_energy_MWD_xy_LISA_s1s2_gated_M5`, `h1_LISA_energy_MWD_xy_LISA_s1s2s4_gated`, `h1_LISA_energy_MWD_xy_LISA_s1s2s4_gated_M5`, `h1_LISA_energy_MWD_xy_s1s2_gated`, `h1_LISA_energy_MWD_xy_s1s2s4_gated`, `h1_LISA_energy_s1s2_gated`, `h1_LISA_energy_s1s2s4_gated`, `h1_LISA_energy_xy_LISA_s1s2_gated`, `h1_LISA_energy_xy_LISA_s1s2_gated_M5`, `h1_LISA_energy_xy_LISA_s1s2s4_gated`, `h1_LISA_energy_xy_LISA_s1s2s4_gated_M5`, `h1_LISA_energy_xy_s1s2_gated`, `h1_LISA_energy_xy_s1s2s4_gated`, `h1_energy_MWD_layer_corr_sci21`, `h1_energy_MWD_layer_corr_sci41`, `h1_energy_layer_corr_sci21`, `h1_energy_layer_corr_sci41`, `h1_tpc_lisa_x`, `h1_tpc_lisa_y`, `h1_wr_diff`, `h1_wr_diff_tpat2`, `h1_wr_diff_tpat6`, `h2_LISA_energy_MWD_vs_layer_LISA_s1s2_gated`, `h2_LISA_energy_MWD_vs_layer_LISA_s1s2_gated_M5`, `h2_LISA_energy_MWD_vs_layer_LISA_s1s2s4_gated`, `h2_LISA_energy_MWD_vs_layer_LISA_s1s2s4_gated_M5`, `h2_LISA_energy_MWD_vs_layer_s1s2_gated`, `h2_LISA_energy_MWD_vs_layer_s1s2s4_gated`, `h2_LISA_energy_MWD_xy_vs_layer_LISA_s1s2_gated`, `h2_LISA_energy_MWD_xy_vs_layer_LISA_s1s2_gated_M5`, `h2_LISA_energy_MWD_xy_vs_layer_LISA_s1s2s4_gated`, `h2_LISA_energy_MWD_xy_vs_layer_LISA_s1s2s4_gated_M5`, `h2_LISA_energy_MWD_xy_vs_layer_s1s2_gated`, `h2_LISA_energy_MWD_xy_vs_layer_s1s2s4_gated`, `h2_LISA_energy_vs_layer_LISA_s1s2_gated`, `h2_LISA_energy_vs_layer_LISA_s1s2_gated_M5`, `h2_LISA_energy_vs_layer_LISA_s1s2s4_gated`, `h2_LISA_energy_vs_layer_LISA_s1s2s4_gated_M5`, `h2_LISA_energy_vs_layer_s1s2_gated`, `h2_LISA_energy_vs_layer_s1s2s4_gated`, `h2_LISA_energy_xy_vs_layer_LISA_s1s2_gated`, `h2_LISA_energy_xy_vs_layer_LISA_s1s2_gated_M5`, `h2_LISA_energy_xy_vs_layer_LISA_s1s2s4_gated`, `h2_LISA_energy_xy_vs_layer_LISA_s1s2s4_gated_M5`, `h2_LISA_energy_xy_vs_layer_s1s2_gated`, `h2_LISA_energy_xy_vs_layer_s1s2s4_gated`, `h2_MUSIC21_vs_LISA_MWD`, `h2_MUSIC21_vs_LISA_febex`, `h2_MUSIC41_vs_LISA_MWD`, `h2_MUSIC41_vs_LISA_febex`, `h2_MUSIC42_vs_LISA_MWD`, `h2_MUSIC42_vs_LISA_febex`, `h2_Z21_vs_AoQs1s2_LISA_MWD_gated`, `h2_Z21_vs_AoQs1s2_LISA_gated`, `h2_Z21_vs_AoQs1s2_s1s2_correlated`, `h2_Z21_vs_AoQs1s2_s1s2s4_correlated`, `h2_Z41_vs_AoQs2s4_LISA_MWD_gated`, `h2_Z41_vs_AoQs2s4_LISA_gated`, `h2_Z41_vs_AoQs2s4_s1s2s4_correlated`, `h2_Z42_vs_AoQs2s4_LISA_MWD_gated`, `h2_Z42_vs_AoQs2s4_LISA_gated`, `h2_Z42_vs_AoQs2s4_s1s2s4_correlated`, `h2_tpc_x_lisa_x`, `h2_tpc_xy_LISA`, `h2_tpc_y_lisa_y`

</details>

<details>
<summary>bPlastDegasCorrelations (2 member identifiers)</summary>

`h1_degas_energy_bplast_corr`, `h1_degas_energy_bplast_corr_sum`

</details>

<details>
<summary>bPlastGermaniumCorrelations (2 member identifiers)</summary>

`h1_germanium_energy_bplast_corr`, `h1_germanium_energy_bplast_corr_sum`

</details>

<details>
<summary>TimeMachineNearline (4 member identifiers)</summary>

`h1_time_delayed`, `h1_time_diff`, `h1_time_undelayed`, `h2_time_diff_corrs`

</details>

<details>
<summary>WhiterabbitCorrelationNearline</summary>

Histogram names are built from the detector pairs listed in `analysis/correlations/WhiterabbitCorrelation.cxx`, for example `h1_whiterabbit_correlation_aida_bplast`.

</details>

<details>
<summary>BB7DegasCorrelationsOnline (3 member identifiers)</summary>

`h1_degas_bb7_wr_dt`, `h1_gamma_after_decay`, `histograms`

</details>

<details>
<summary>BB7GermaniumCorrelationsOnline (3 member identifiers)</summary>

`h1_gamma_after_decay`, `h1_germanium_bb7_wr_dt`, `histograms`

</details>

<details>
<summary>FrsAidaCorrelationsOnline (6 member identifiers)</summary>

`h1_AidaImplant_ZvsAoQGated_energy`, `h1_AidaImplant_ZvsAoQGated_energy_stopped`, `h1_stopped_implanted_passed_gate`, `h2_AidaImplant_ZvsAoQGated_position`, `h2_AidaImplant_ZvsAoQGated_position_stopped`, `histograms`

</details>

<details>
<summary>LisaFrsCorrelationsOnline (15 member identifiers)</summary>

`h1_energy_MWD_layer_corr_sci41`, `h1_energy_layer_corr_sci41`, `h1_tpc_lisa_x`, `h1_tpc_lisa_y`, `h1_wr_diff`, `h1_wr_diff_tpat2`, `h1_wr_diff_tpat6`, `h2_MUSIC21_vs_LISA_MWD`, `h2_MUSIC21_vs_LISA_febex`, `h2_MUSIC41_vs_LISA_MWD`, `h2_MUSIC41_vs_LISA_febex`, `h2_tpc_x_lisa_x`, `h2_tpc_xy_LISA`, `h2_tpc_y_lisa_y`, `histograms`

</details>

<details>
<summary>TimeMachineOnline (5 member identifiers)</summary>

`h1_time_delayed`, `h1_time_diff`, `h1_time_undelayed`, `h2_time_diff_corrs`, `histograms`

</details>

<details>
<summary>WhiterabbitCorrelationOnline</summary>

Histogram names are built from the detector pairs listed in `analysis/correlations/WhiterabbitCorrelation.cxx`, for example `h1_whiterabbit_correlation_aida_bplast`.

</details>

<details>
<summary>bPlastDegasCorrelationsOnline (2 member identifiers)</summary>

`h1_degas_energy_bplast_corr`, `h1_degas_energy_bplast_corr_sum`

</details>

<details>
<summary>bPlastGermaniumCorrelationsOnline (2 member identifiers)</summary>

`h1_germanium_energy_bplast_corr`, `h1_germanium_energy_bplast_corr_sum`

</details>

<details>
<summary>BetaIonCorrelations (24 member identifiers)</summary>

`h1_aida_germanium_dt`, `h1_all_gammas`, `h1_beta_gamma_bkg`, `h1_beta_gamma_corr_energy`, `h1_beta_gamma_diff`, `h1_cluster_size_x`, `h1_cluster_size_y`, `h1_decay_e`, `h1_decay_gamma_dt`, `h1_decay_mult`, `h1_gammas_inside_gate`, `h1_imp_decay_dt`, `h1_imp_mult`, `h1_imp_stopped_mult`, `h1_implant_e`, `h1_relevant_decay_mult`, `h1_relevant_decay_mult_less_than`, `h1_relevant_imps_per_decay`, `h1_strip_mult`, `h2_ZvsAoQ`, `h2_ZvsAoQ_inside_gate`, `h2_decay_pos_xy`, `h2_imp_stopped_pos_xy`, `h2_implant_pos_xy`

</details>

<details>
<summary>BetaIonDegasCorrelations (removed) (24 member identifiers)</summary>

`h1_aida_degas_dt`, `h1_all_gammas`, `h1_beta_gamma_bkg`, `h1_beta_gamma_corr_energy`, `h1_beta_gamma_diff`, `h1_cluster_size_x`, `h1_cluster_size_y`, `h1_decay_e`, `h1_decay_gamma_dt`, `h1_decay_mult`, `h1_gammas_inside_gate`, `h1_imp_decay_dt`, `h1_imp_mult`, `h1_imp_stopped_mult`, `h1_implant_e`, `h1_relevant_decay_mult`, `h1_relevant_decay_mult_less_than`, `h1_relevant_imps_per_decay`, `h1_strip_mult`, `h2_ZvsAoQ`, `h2_ZvsAoQ_inside_gate`, `h2_decay_pos_xy`, `h2_imp_stopped_pos_xy`, `h2_implant_pos_xy`

</details>

<details>
<summary>FrsAidaBplastGermaniumCorrelations (removed, previously outside the build) (14 member identifiers)</summary>

`h1_bplast_abs_time`, `h1_bplast_fastToT`, `h1_bplast_fast_hitpatterns`, `h1_bplast_rel_time`, `h1_bplast_slowToT`, `h1_bplast_slow_hitpatterns`, `h2_aida_implants_dssd1_frs_gated`, `h2_aida_implants_dssd2_frs_gated`, `h2_bplast_fast_vs_slow_gated`, `h2_bplast_slowToT_vs_fastToT`, `h2_frs_Z_vs_AoQ_gated`, `h2_frs_Z_vs_Z2_gated`, `h2_frs_x2_vs_AoQ_gated`, `h2_frs_x4_vs_AoQ_gated`

</details>

<details>
<summary>BGONearlineSpectra (5 member identifiers)</summary>

`h1_bgo_energy`, `h1_bgo_time`, `h1_germanium_bgo_veto_energy`, `h1_germanium_bgo_veto_timedifferences`, `h1_germanium_bgo_vetotrue_energy`

</details>

<details>
<summary>DegasBGONearlineSpectra (5 member identifiers)</summary>

`h1_bgo_energy`, `h1_bgo_time`, `h1_degas_bgo_veto_energy`, `h1_degas_bgo_veto_timedifferences`, `h1_degas_bgo_vetotrue_energy`

</details>

<details>
<summary>FatimaTimingAnalysisSummedDegasGated (2 member identifiers)</summary>

`h_energy_E1_E2_dt`, `h_energy_E1_dt_vs_E`

</details>

<details>
<summary>FatimaTimingAnalysisSummedGeGated (2 member identifiers)</summary>

`h_energy_E1_E2_dt`, `h_energy_E1_dt_vs_E`

</details>

<details>
<summary>BGOOnlineSpectra (6 member identifiers)</summary>

`h1_bgo_energy`, `h1_bgo_time`, `h1_germanium_bgo_veto_energy`, `h1_germanium_bgo_veto_timedifferences`, `h1_germanium_bgo_vetotrue_energy`, `histograms`

</details>

<details>
<summary>DegasBGOOnlineSpectra (6 member identifiers)</summary>

`h1_bgo_energy`, `h1_bgo_time`, `h1_degas_bgo_veto_energy`, `h1_degas_bgo_veto_timedifferences`, `h1_degas_bgo_vetotrue_energy`, `histograms`

</details>
