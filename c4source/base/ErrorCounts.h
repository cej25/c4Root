#ifndef ErrorCounts_H
#define ErrorCounts_H 1

#include <cstdint>
#include <string>
#include <vector>

/* Errors per detector, counted by the unpacker since the start of the run.
 * Filled by the unpacker, through ErrorCountReader. The detectors are the
 * subevents in the EVENT part of the .spec file.
 */
struct EXT_STR_h101_errcnt_t
{
    static const int kMax = 64; // detectors in one unpacker
    uint32_t read[kMax];        // times in the data, including those with an error
    uint32_t bad[kMax];
    uint32_t other; // events with an error that is not in a known detector
};

struct ErrorCounts
{
    std::vector<std::string> names; // known from the first event on
    const EXT_STR_h101_errcnt_t* data = nullptr;
};

#endif /* ErrorCounts_H */
