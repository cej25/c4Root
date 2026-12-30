#ifndef WHITERABBIT_CORRELATION_ONLINE_H
#define WHITERABBIT_CORRELATION_ONLINE_H

#include "WhiterabbitCorrelation.h"

class WhiterabbitCorrelationOnline : public WhiterabbitCorrelation
{
public:
    explicit WhiterabbitCorrelationOnline(const TString& name = "WhiterabbitCorrelationOnline", Int_t verbose = 1);
    ClassDefOverride(WhiterabbitCorrelationOnline, 0);
};

#endif
