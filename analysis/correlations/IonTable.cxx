#include "IonTable.h"

#include "TDirectory.h"
#include "TFile.h"
#include "TMemFile.h"
#include "TROOT.h"
#include "TString.h"
#include "TTree.h"

#include <algorithm>
#include <utility>

std::unique_ptr<IonTable> IonTable::Create(const std::string& path, Double_t window,
                                           const std::vector<std::string>& gammaDetectors, bool betweenSpills)
{
    TDirectory::TContext context;
    std::unique_ptr<IonTable> table(new IonTable);
    table->fFile.reset(TFile::Open(path.c_str(), "RECREATE"));
    if (!table->fFile || table->fFile->IsZombie()) return nullptr;
    table->Book(window, gammaDetectors, betweenSpills);
    return table;
}

std::unique_ptr<IonTable> IonTable::CreateInMemory(Double_t window, const std::vector<std::string>& gammaDetectors,
                                                   bool betweenSpills)
{
    TDirectory::TContext context;
    std::unique_ptr<IonTable> table(new IonTable);
    table->fFile = std::make_unique<TMemFile>("live_ions.root", "RECREATE");
    if (table->fFile->IsZombie()) return nullptr;
    // Otherwise the web page of the online run lists this file.
    gROOT->GetListOfFiles()->Remove(table->fFile.get());
    table->Book(window, gammaDetectors, betweenSpills);
    return table;
}

void IonTable::Book(Double_t window, const std::vector<std::string>& gammaDetectors, bool betweenSpills)
{
    TDirectory::TContext context(fFile.get());
    auto* tree = fTree = new TTree("Ions", "One row per stopped ion");
    auto& row = fRow;
    fWindow = window;
    tree->Branch("frs_hits", &row.frsHits);
    tree->Branch("z21", &row.z21);
    tree->Branch("z41", &row.z41);
    tree->Branch("z42", &row.z42);
    tree->Branch("aoq_s1s2", &row.aoqS1S2);
    tree->Branch("aoq_s2s4", &row.aoqS2S4);
    tree->Branch("x2", &row.x2);
    tree->Branch("x4", &row.x4);
    tree->Branch("dEdeg_z41", &row.dEdegZ41);
    tree->Branch("sci42E", &row.sci42E);
    tree->Branch("z41_driftcorr", &row.z41Driftcorr);
    tree->Branch("aoq_s2s4_driftcorr", &row.aoqS2S4Driftcorr);
    tree->Branch("time", &row.time);
    tree->Branch("dssd", &row.dssd);
    tree->Branch("x", &row.x);
    tree->Branch("y", &row.y);
    tree->Branch("energy", &row.energy);
    tree->Branch("window", &fWindow);
    tree->Branch("beta_dt", &row.betaTime);
    tree->Branch("beta_energy", &row.betaEnergy);
    tree->Branch("beta_latest", &row.betaLatest);
    if (betweenSpills)
    {
        tree->Branch("open_from", &row.openFrom);
        tree->Branch("open_to", &row.openTo);
    }
    row.gammas.resize(gammaDetectors.size());
    for (std::size_t i = 0; i < gammaDetectors.size(); ++i)
    {
        TString name = gammaDetectors[i].c_str();
        name.ToLower();
        tree->Branch(name + "_energy", &row.gammas[i].energy);
        tree->Branch(name + "_dt", &row.gammas[i].time);
        tree->Branch(name + "_beta", &row.gammas[i].beta);
    }
}

IonTable::~IonTable()
{
    Close();
}

void IonTable::Fill(IonRow& row)
{
    // The tree reads from fRow, so its gamma lists must stay at the same addresses.
    row.gammas.resize(fRow.gammas.size());
    auto gammas = std::move(fRow.gammas);
    for (std::size_t i = 0; i < gammas.size(); ++i) gammas[i] = std::move(row.gammas[i]);
    fRow = std::move(row);
    fRow.gammas = std::move(gammas);
    if (fTree->Fill() < 0) fFailed = true;
}

bool IonTable::Close()
{
    if (!fFile) return !fFailed;
    TDirectory::TContext context(fFile.get());
    if (fTree->Write("", TObject::kOverwrite) <= 0 || fFile->TestBit(TFile::kWriteError)) fFailed = true;
    fFile->Close();
    fTree = nullptr;
    fFile.reset();
    return !fFailed;
}

std::vector<char> IonTable::CloseInMemory()
{
    auto* file = dynamic_cast<TMemFile*>(fFile.get());
    if (!file) return {};
    TDirectory::TContext context(file);
    std::vector<char> bytes;
    if (file->Write() > 0 && !fFailed && !file->TestBit(TFile::kWriteError))
    {
        bytes.resize(file->GetSize());
        if (file->CopyTo(bytes.data(), bytes.size()) != static_cast<Long64_t>(bytes.size())) bytes.clear();
        // The memory comes in blocks of 2 MB, and the file ends somewhere in the last one.
        bytes.resize(std::min<std::size_t>(bytes.size(), file->GetEND()));
    }
    fFailed = bytes.empty();
    fTree = nullptr;
    fFile.reset();
    return bytes;
}

Long64_t IonTable::Entries() const
{
    return fTree ? fTree->GetEntries() : 0;
}

std::size_t IonTable::Bytes() const
{
    return fFile ? fFile->GetEND() : 0;
}
