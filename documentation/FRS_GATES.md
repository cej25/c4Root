# Drawing gates on FRS ions

A gate selects one ion, or a group of ions, by its place in the identification plots. c4Root reads it from a small ROOT file, one per ion.

## Draw one

With the c4Root environment loaded (`config.sh`), go to the folder where the gate should be saved, and give the script your data file:

```sh
root -l run_0001.root /path/to/c4Root/macros/util/draw_frs_gate.C
```

For step-by-step instructions in the terminal, start the script without a data file, or type `?` at any time while it runs.

1. **Type the ion**, for example `166Tb`. The plot zooms in, and a red cross marks where that ion should be if the calibration is right and the ion is fully stripped.
2. **Click around the ion, and double-click to close the cut.** The scissors tool is already selected.
3. **Read how many ions are inside**, and press Enter to save. Points can still be dragged with the mouse before that. `r` draws again, `w` shows the whole plot and `s` skips the cut.
4. **Add another cut** to make the gate stricter, for example Z41 against Z42, or press Enter to go to the next ion.

![A cut around 166Tb, with made-up ions](images/draw_frs_gate.png)

The script saves `166Tb.root` with the cut names and axes that c4Root expects. At the end it prints the lines for the run macro:

```cpp
std::vector<FrsGate*> frsGates{
  new FrsGate("166Tb", "/path/to/166Tb.root"),
};
```

- **Other names** such as `ZEu` or `allTb` also work. The whole plot is then shown, and you can zoom before drawing.
- **To change a gate**, type its name again in the same folder. The old cut is shown in grey and is replaced when you save a new one of the same kind.

## Which file to use

| File | What you can do |
|---|---|
| With the `evt` tree and `FrsHitData` | Everything. Each plot shows only the ions that pass the cuts already made. |
| Ion table from `IonCorrelations::SaveIonTable` | The same, for stopped ions only. See [ION_CORRELATIONS.md](ION_CORRELATIONS.md). |
| Folder of a live ion table, as `"/path/to/live_ions/ions_*.root"` | The same, while the beam is on. See [ION_CORRELATIONS.md](ION_CORRELATIONS.md#trying-new-gates-while-the-beam-is-on). |
| Online or nearline histograms | One plot at a time. A histogram cannot show how several cuts work together. |

Several trees or ion tables are added up. Put them all on the command line, or use wildcards: `root -l '/path/to/c4Root/macros/util/draw_frs_gate.C("run_*.root")'`.

The script uses the TAC identification if the file has it, and the multi-hit TDC otherwise. It prints which one. Give `"mhtdc"` or `"tac"` as second argument to choose.

## Which cuts count

A gate passes an ion that is inside **all** the cuts in its file. A kind of cut that is not in the file always passes.

| Cut | x axis | y axis |
|---|---|---|
| `cut_Z41_AoQs2s4` | A/Q | Z41 |
| `cut_Z41_Z42` | Z42 | Z41 |
| `cut_x2_AoQs2s4` | A/Q | x at S2 |
| `cut_x4_AoQs2s4` | A/Q | x at S4 |
| `cut_dEdeg_Z41` | energy loss in the S2 degrader | Z41 |
| `cut_sci42E_Z41` | energy in SC42 | Z41 |

- **Not every task uses every cut.** `IonCorrelations`, the FATIMA correlations and the FRS spectra use all of them. The DEGAS and Germanium correlations use only `cut_Z41_AoQs2s4`.
- **TAC or multihit TDC.** The DEGAS and FATIMA correlations identify the ion with the TAC. `SetMultiHit(true)` switches them to the multihit TDC (not in the online FATIMA task). Z and A/Q differ a little between the two, so draw the gate on the one you use.
- **A/Q is not the same everywhere.** `IonCorrelations` and the DEGAS, Germanium and AIDA correlations use A/Q without the angle correction, which is what the script shows. The FATIMA correlations and the gated FRS spectra use the corrected A/Q. Give `"corr"` as second argument to draw a gate for those.
- **Older gate files** have other cut names, which c4Root skips with a warning. `macros/util/rename_frs_gate_cuts.C` adds the current names.
- **LISA** has its own script, `make_frs_gates_seq_mhtdc_lisa.cpp`, which also makes S1-S2 cuts.
