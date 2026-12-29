/******************************************************************************
 *   Copyright (C) 2024 GSI Helmholtzzentrum für Schwerionenforschung GmbH    *
 *   Copyright (C) 2024 Members of HISPEC/DESPEC Collaboration                *
 *                                                                            *
 *             This software is distributed under the terms of the            *
 *                 GNU General Public Licence (GPL) version 3,                *
 *                    copied verbatim in the file "LICENSE".                  *
 *                                                                            *
 * In applying this license GSI does not waive the privileges and immunities  *
 * granted to it by virtue of its status as an Intergovernmental Organization *
 * or submit itself to any jurisdiction.                                      *
 ******************************************************************************
 ******************************************************************************/

// FairRoot
#include "FairRootManager.h"
#include "FairRunOnline.h"

// c4
#include "ErrorCountSpectra.h"
#include "ErrorCounts.h"
#include "c4Logger.h"

// ROOT
#include "TDirectory.h"
#include "TFile.h"
#include "TFolder.h"
#include "TH1D.h"
#include "THttpServer.h"

ErrorCountSpectra::ErrorCountSpectra()
    : ErrorCountSpectra(nullptr)
{
}

ErrorCountSpectra::ErrorCountSpectra(const ErrorCounts* counts)
    : FairTask("ErrorCountSpectra", 1)
    , fCounts(counts)
{
}

ErrorCountSpectra::~ErrorCountSpectra() {}

InitStatus ErrorCountSpectra::Init()
{
    c4LOG_IF(fatal, !fCounts, "ErrorCountSpectra needs the counts from ErrorCountReader.");

    FairRootManager* mgr = FairRootManager::Instance();
    c4LOG_IF(fatal, !mgr, "FairRootManager not found");

    TDirectory::TContext context(nullptr);
    auto histograms = dynamic_cast<TFolder*>(mgr->GetObject("Histograms"));
    fOnline = histograms != nullptr;
    if (fOnline)
    {
        fDirectory = new TDirectory("Data Errors", "Data Errors", "", 0);
        histograms->Add(fDirectory);
    }
    else
    {
        fDirectory = mgr->GetOutFile()->mkdir("Data Errors");
    }
    fDirectory->cd();

    // The bins get their names with the first event.
    h_errors = new TH1D("h_errors", "Data errors per detector;;Errors", 1, 0, 1);
    h_errors_percent = new TH1D("h_errors_percent", "Data errors per detector, whole run;;Errors [%]", 1, 0, 1);
    h_errors_recent = new TH1D("h_errors_recent",
                               Form("Data errors per detector, last %d events;;Errors [%%]", fRecentEvents), 1, 0, 1);
    for (TH1D* histogram : { h_errors, h_errors_percent, h_errors_recent })
    {
        histogram->SetStats(0);
        histogram->SetMinimum(0);
        histogram->SetFillColor(kRed - 7);
    }

    FairRunOnline* run = FairRunOnline::Instance();
    if (run && run->GetHttpServer())
    {
        run->GetHttpServer()->Register("", this);
        run->GetHttpServer()->RegisterCommand("Reset_Error_Histos", Form("/Objects/%s/->Reset_Histo()", GetName()));
    }

    return kSUCCESS;
}

ErrorCountSpectra::Counts ErrorCountSpectra::GetCounts() const
{
    Counts counts;
    for (size_t i = 0; i < fCounts->names.size(); i++)
    {
        counts.read.push_back(fCounts->data->read[i]);
        counts.bad.push_back(fCounts->data->bad[i]);
    }
    counts.bad.push_back(fCounts->data->other);
    return counts;
}

void ErrorCountSpectra::SetLabels()
{
    const auto& names = fCounts->names;
    int n = names.size();

    h_errors->SetBins(n + 1, 0, n + 1);
    h_errors->GetXaxis()->SetBinLabel(n + 1, "elsewhere");
    h_errors_percent->SetBins(n, 0, n);
    h_errors_recent->SetBins(n, 0, n);
    for (TH1D* histogram : { h_errors, h_errors_percent, h_errors_recent })
        for (int i = 0; i < n; i++)
            histogram->GetXaxis()->SetBinLabel(i + 1, names[i].c_str());

    // Everything since the start of the run counts, also before the first event we get.
    fStart.read.assign(n, 0);
    fStart.bad.assign(n + 1, 0);
    fRecent = fStart;
}

void ErrorCountSpectra::FillPercent(TH1D* histogram, const Counts& now, const Counts& from)
{
    for (size_t i = 0; i < now.read.size(); i++)
    {
        // Unsigned, so also right when a count has passed 2^32.
        uint32_t read = now.read[i] - from.read[i];
        uint32_t bad = now.bad[i] - from.bad[i];
        histogram->SetBinContent(i + 1, read ? 100. * bad / read : 0);
    }
}

void ErrorCountSpectra::FillTotals()
{
    Counts now = GetCounts();
    for (size_t i = 0; i < now.bad.size(); i++)
        h_errors->SetBinContent(i + 1, uint32_t(now.bad[i] - fStart.bad[i]));
    FillPercent(h_errors_percent, now, fStart);
}

void ErrorCountSpectra::Exec(Option_t* option)
{
    if (fCounts->names.empty())
        return; // the reader has already warned

    if (fStart.bad.empty())
        SetLabels();

    FillTotals();

    if (++fNEvents % fRecentEvents == 0)
    {
        Counts now = GetCounts();
        FillPercent(h_errors_recent, now, fRecent);
        fRecent = now;
    }
}

void ErrorCountSpectra::Reset_Histo()
{
    if (fStart.bad.empty())
        return;
    c4LOG(info, "Resetting the data error histograms.");
    fStart = fRecent = GetCounts();
    fNEvents = 0;
    for (TH1D* histogram : { h_errors, h_errors_percent, h_errors_recent })
        histogram->Reset("ICES");
}

void ErrorCountSpectra::FinishTask()
{
    if (fOnline || !fDirectory)
        return;
    TDirectory::TContext context(nullptr);
    fDirectory->Write();
}

ClassImp(ErrorCountSpectra)
