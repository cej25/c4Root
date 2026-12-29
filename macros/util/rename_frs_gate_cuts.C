// Give the cuts in older gate files the names that FrsGate reads. Without this, FrsGate skips them and every ion passes.
//
//   root -l -b -q 'macros/util/rename_frs_gate_cuts.C("166Tb.root,162Eu.root")'
//
// Run it with the c4Root environment (config.sh) loaded. The cut is copied, so the old name stays in the file too.
// If it cannot tell which Z of a Z1-Z2 cut is on x, it says so: run it again with "Z41" or "Z42" as second argument.

bool rename_frs_gate_cuts(const char* files, const TString& unlabelledX = "")
{
    bool ok = true;
    std::unique_ptr<TObjArray> list(TString(files).Tokenize(", "));
    for (auto* entry : *list)
    {
        std::unique_ptr<TFile> file(TFile::Open(entry->GetName(), "UPDATE"));
        if (!file || file->IsZombie() || !file->IsWritable())
        {
            std::cerr << "Cannot change " << entry->GetName() << "\n";
            ok = false;
            continue;
        }
        for (const char* oldName : {"cut_Z_AoQ", "cut_Z_Z2", "cut_x2_AoQ", "cut_x4_AoQ", "cut_dEdeg_Z", "cut_sci42E_Z"})
        {
            const char* newName = FrsGate::CurrentCutName(oldName);
            std::unique_ptr<TCutG> cut(file->Get<TCutG>(oldName));
            if (!cut || file->GetKey(newName)) continue;
            // FrsGate needs A/Q, the energy loss or Z42 on x. Some older cuts were drawn the other way round.
            const TString name = oldName;
            const auto isAoQ = [&](const double* values) {
                return TMath::MinElement(cut->GetN(), values) > 1 && TMath::MaxElement(cut->GetN(), values) < 4;
            };
            bool swapped = false;
            if (name.EndsWith("AoQ")) swapped = !isAoQ(cut->GetX()) && isAoQ(cut->GetY());
            if (name == "cut_dEdeg_Z") swapped = TString(cut->GetVarY()).Contains("dEdeg");
            // The S100 scripts had Z41 on x. Later ones have Z42 on x, even where the label says fID_z41.
            if (name == "cut_Z_Z2")
            {
                const TString label = cut->GetVarX();
                if (!label.Contains("fID_z") && unlabelledX != "Z41" && unlabelledX != "Z42")
                {
                    std::cerr << entry->GetName() << ": " << oldName << " does not say which Z is on x\n";
                    ok = false;
                    continue;
                }
                swapped = label.Contains("fID_z") ? label == "FrsHitData.fID_z" : unlabelledX == "Z41";
            }
            if (swapped)
            {
                for (int i = 0; i < cut->GetN(); ++i) cut->SetPoint(i, cut->GetPointY(i), cut->GetPointX(i));
                const TString varX = cut->GetVarX();
                cut->SetVarX(cut->GetVarY());
                cut->SetVarY(varX);
            }
            else if (name == "cut_dEdeg_Z" && !TString(cut->GetVarX()).Contains("dEdeg"))
            {
                std::cerr << entry->GetName() << ": " << oldName << " does not say which axis is Z. Draw it again\n";
                ok = false;
                continue;
            }
            cut->SetName(newName);
            file->cd();
            cut->Write(newName);
            std::cout << entry->GetName() << ": " << oldName << " -> " << newName << (swapped ? ", axes swapped" : "") << "\n";
        }
    }
    return ok;
}
