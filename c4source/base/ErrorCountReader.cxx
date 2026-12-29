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

#include "ErrorCountReader.h"
#include "c4Logger.h"

extern "C"
{
#include "ext_data_client.h"
}

#include <cstdlib>
#include <cstring>

ErrorCountReader::ErrorCountReader(EXT_STR_h101_errcnt_t* data, size_t offset)
    : c4Reader("ErrorCountReader")
    , fData(data)
    , fOffset(offset)
    , fInfo(nullptr)
    , fFirst(kTRUE)
{
    fCounts.data = data;
}

ErrorCountReader::~ErrorCountReader() {}

Bool_t ErrorCountReader::Init(ext_data_struct_info* a_struct_info)
{
    fInfo = a_struct_info;
    // Items that the unpacker does not send are never written.
    memset(fData, 0, sizeof(*fData));

    // All are optional, so that an unpacker without the counts still works.
    auto add = [&](const uint32_t* item, const TString& name)
    {
        size_t offset = fOffset + ((const char*)item - (const char*)fData);
        return ext_data_struct_info_item(*a_struct_info, offset, sizeof(*item), EXT_DATA_ITEM_TYPE_UINT32,
                                         "", -1, name.Data(), "", -1, EXT_DATA_ITEM_FLAGS_OPTIONAL) == 0;
    };

    bool ok = add(&fData->other, "ERRCNT_OTHER");
    for (int i = 0; i < EXT_STR_h101_errcnt_t::kMax; i++)
    {
        ok &= add(&fData->read[i], Form("ERRCNT_READ_%d", i));
        ok &= add(&fData->bad[i], Form("ERRCNT_BAD_%d", i));
    }

    if (!ok)
    {
        c4LOG(error, "Failed to setup structure information.");
        return kFALSE;
    }
    return kTRUE;
}

/* The unpacker sends each name as part of an item name: ERRCNT_NAME_<i>_<name> */
void ErrorCountReader::FindNames()
{
    const char prefix[] = "ERRCNT_NAME_";
    const char* item;
    uint32_t offset, success;

    for (int restart = 1;
         ext_data_struct_info_map_success(*fInfo, restart, &item, &offset, &success) == 1;
         restart = 0)
    {
        if (strncmp(item, prefix, strlen(prefix)) != 0)
            continue;
        char* name;
        unsigned long i = strtoul(item + strlen(prefix), &name, 10);
        if (*name != '_' || i >= EXT_STR_h101_errcnt_t::kMax)
            continue;
        if (fCounts.names.size() <= i)
            fCounts.names.resize(i + 1);
        fCounts.names[i] = name + 1;
    }

    if (fCounts.names.empty())
        c4LOG(warn, "The unpacker sends no error counts. Build it with 2cesb and add --error-counts to its options.");
}

Bool_t ErrorCountReader::Read()
{
    if (fFirst)
        FindNames();
    fFirst = kFALSE;
    return kTRUE;
}

ClassImp(ErrorCountReader);
