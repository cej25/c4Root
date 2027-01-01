#ifndef ION_TABLE_H
#define ION_TABLE_H

#include "Rtypes.h"

#include <cstddef>
#include <limits>
#include <memory>
#include <string>
#include <vector>

class TFile;
class TTree;

// One stopped ion with the betas, and the gammas seen with them, at its position.
struct IonRow
{
    static constexpr Float_t missing = std::numeric_limits<Float_t>::quiet_NaN();

    // Identification from the FRS. Only filled when frs_hits is 1.
    Int_t frsHits = 0;
    Float_t z21 = missing;
    Float_t z41 = missing;
    Float_t z42 = missing;
    Float_t aoqS1S2 = missing;
    Float_t aoqS2S4 = missing;
    Float_t x2 = missing;
    Float_t x4 = missing;
    Float_t dEdegZ41 = missing;
    Float_t sci42E = missing;
    Float_t z41Driftcorr = missing;
    Float_t aoqS2S4Driftcorr = missing;

    // Where and when it stopped
    Long64_t time = 0;
    Int_t dssd = 0;
    Double_t x = 0;
    Double_t y = 0;
    Double_t energy = 0;

    // Every beta at its position up to one window before or after it. Times are beta minus ion.
    std::vector<Double_t> betaTime;
    std::vector<Double_t> betaEnergy;
    std::vector<Int_t> betaLatest; // 1 if this ion is the latest one before the beta

    // Only with UseDecaysBetweenSpills: the times before and after the ion that count, as the start
    // and end of each part [s].
    std::vector<Double_t> openFrom;
    std::vector<Double_t> openTo;

    struct Gammas
    {
        std::vector<Double_t> energy;
        std::vector<Double_t> time; // Time of the beta they were seen with
        std::vector<Int_t> beta;    // Position of that beta in the beta lists
    };
    std::vector<Gammas> gammas; // One per gamma detector
};

// Writes ions to the "Ions" tree of its own file. Columns: documentation/ION_CORRELATIONS.md
class IonTable
{
public:
    // window is the implant-beta window in seconds. Null if the file cannot be written.
    static std::unique_ptr<IonTable> Create(const std::string& path, Double_t window,
                                            const std::vector<std::string>& gammaDetectors, bool betweenSpills);
    // The same without a file on disk, for LiveIonTable.
    static std::unique_ptr<IonTable> CreateInMemory(Double_t window, const std::vector<std::string>& gammaDetectors,
                                                    bool betweenSpills);
    ~IonTable();

    void Fill(IonRow& row); // Takes the contents of row
    bool Close();           // False if the table could not be saved in full
    std::vector<char> CloseInMemory(); // The contents of the file, or nothing if that failed
    Long64_t Entries() const;
    std::size_t Bytes() const; // Size of the file so far

private:
    IonTable() = default;
    void Book(Double_t window, const std::vector<std::string>& gammaDetectors, bool betweenSpills);

    std::unique_ptr<TFile> fFile;
    TTree* fTree = nullptr; // Owned by fFile
    IonRow fRow;
    Double_t fWindow = 0;
    bool fFailed = false;
};

#endif
