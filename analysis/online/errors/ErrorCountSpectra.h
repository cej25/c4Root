#ifndef ErrorCountSpectra_H
#define ErrorCountSpectra_H

#include "FairTask.h"

#include <cstdint>
#include <vector>

struct ErrorCounts;
class TDirectory;
class TH1D;

/* Shows which detector the data errors come from, in the folder "Data Errors".
 * The folder is on the web page if the macro registers "Histograms", like for the
 * other online spectra. Otherwise it is saved in the output file.
 *
 * The unpacker must be built with 2cesb, and started with --error-counts. In the macro:
 *
 *   EXT_STR_h101_errcnt_t errors; // in the struct EXT_STR_h101
 *
 *   ErrorCountReader* errorreader = new ErrorCountReader(&ucesb_struct.errors, offsetof(EXT_STR_h101, errors));
 *   source->AddReader(errorreader);
 *   run->AddTask(new ErrorCountSpectra(errorreader->GetCounts()));
 */
class ErrorCountSpectra : public FairTask
{
  public:
    ErrorCountSpectra();
    ErrorCountSpectra(const ErrorCounts* counts);
    virtual ~ErrorCountSpectra();

    virtual InitStatus Init() override;
    virtual void Exec(Option_t* option) override;
    virtual void FinishTask() override;
    virtual void Reset_Histo();

    /* The "recent" spectrum is renewed after this many events */
    void SetRecentEvents(int events) { fRecentEvents = events > 0 ? events : 1; }

  private:
    struct Counts
    {
        std::vector<uint32_t> read;
        std::vector<uint32_t> bad; // the last one is for errors outside the detectors
    };

    Counts GetCounts() const;
    void SetLabels();
    void FillPercent(TH1D* histogram, const Counts& now, const Counts& from);
    void FillTotals();

    const ErrorCounts* fCounts; //!
    int fRecentEvents = 10000;
    int fNEvents = 0;
    Counts fStart;  //! at the last reset
    Counts fRecent; //! at the start of the current recent events

    TDirectory* fDirectory = nullptr;   //!
    TH1D* h_errors = nullptr;           //!
    TH1D* h_errors_percent = nullptr;   //!
    TH1D* h_errors_recent = nullptr;    //!
    Bool_t fOnline = kFALSE;            //!

  public:
    ClassDefOverride(ErrorCountSpectra, 0)
};

#endif /* ErrorCountSpectra_H */
