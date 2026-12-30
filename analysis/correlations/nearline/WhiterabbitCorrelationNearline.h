#ifndef WHITERABBIT_CORRELATION_NEARLINE_H
#define WHITERABBIT_CORRELATION_NEARLINE_H

#include "WhiterabbitCorrelation.h"

class WhiterabbitCorrelationNearline : public WhiterabbitCorrelation
{
public:
    explicit WhiterabbitCorrelationNearline(const TString& name = "WhiterabbitCorrelationNearline", Int_t verbose = 1);
    ClassDefOverride(WhiterabbitCorrelationNearline, 0);
};

#endif
