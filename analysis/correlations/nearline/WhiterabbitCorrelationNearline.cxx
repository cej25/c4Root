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
 *                       C.E. Jones, J.P. Bormans                             *
 *                              17.12.24                                      *
 ******************************************************************************/

#include "WhiterabbitCorrelationNearline.h"

WhiterabbitCorrelationNearline::WhiterabbitCorrelationNearline(const TString& name, Int_t verbose)
    : WhiterabbitCorrelation(name, verbose, false)
{
}

ClassImp(WhiterabbitCorrelationNearline)
