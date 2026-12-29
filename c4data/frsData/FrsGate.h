#ifndef FrsGate_H
#define FrsGate_H

#include "TCutG.h"

class FrsGate
{
    public:
        FrsGate(std::string gate_name, std::string file_name);

        virtual ~FrsGate();

        std::string GetName();

        // The name that this class reads for a cut saved under its name from before S1-S2 gates existed.
        static const char* CurrentCutName(const std::string& oldName);
    
        bool PassedGate(/*double Z21,*/ double Z41, double Z42, double x2, double x4, double AoQs2s4,/*double AoQs1s2,*/ double dEdegZ41, double sci42E);
        // what happened here.. lol


        bool PassedS1S2(double Z21, double AoQs1s2, double x2);
        bool Passed_Z21vsAoQs1s2(double Z21, double AoQs1s2);
        bool Passed_x2vsAoQs1s2(double x2, double AoQs1s2);

        bool PassedS2S4(double Z41, double Z42, double x2, double x4, double AoQs2S4, double dEdegZ41, double sci42E);
        bool Passed_Z41vsAoQs2s4(double Z41, double AoQs2s4); //
        bool Passed_Z42vsAoQs2s4(double Z42, double AoQs2s4); //
        bool Passed_x2vsAoQs2s4(double x2, double AoQs2s4);
        bool Passed_x4vsAoQs2s4(double x4, double AoQs2s4);
        bool Passed_dEdegZ41vsZ41(double Z41, double dEdegZ41);
        bool Passed_sci42EvsZ41(double Z41, double dEdegZ41);
        bool Passed_Z41vsZ42(double Z41, double Z42); //
        bool Passed_Z41vsAoQs2s4_driftcorr(double Z41_driftcorr, double AoQs2s4_driftcorr);

        bool PassedAllGates(double Z21, double x2, double AoQs1s2, double Z41, double Z42, double x4, double AoQs2S4, double dEdegZ41, double sci42E);
        bool Passed_Z21vsZ41(double Z21, double Z41);
        
        bool cut_Z21vsAoQs1s2_exists() {  return cut_Z21_AoQs1s2 != nullptr; }
        bool cut_x2vsAoQs1s2_exists() {  return cut_x2_AoQs1s2 != nullptr; } 

        bool cut_Z41vsAoQs2s4_exists() {  return cut_Z41_AoQs2s4 != nullptr; } 
        bool cut_Z42vsAoQs2s4_exists() {  return cut_Z42_AoQs2s4 != nullptr; } 

        bool cut_Z41vsZ42_exists() {  return cut_Z41_Z42 != nullptr; }
        bool cut_x2vsAoQs2s4_exists() {  return cut_x2_AoQs2s4 != nullptr; } 
        bool cut_x4vsAoQs2s4_exists() {  return cut_x4_AoQs2s4 != nullptr; } 
        bool cut_dEvsZ41_exists() {  return cut_dEdegZ41_Z41 != nullptr; } 
        bool cut_ZvsAoQ_driftcorr_exists() {  return cut_Z41_AoQs2s4_driftcorr != nullptr; } 

        bool cut_Z21vsZ41_exists() {  return cut_Z21_Z41 != nullptr; } 


    public:
        std::string gate_name;

        TCutG* cut_Z21_AoQs1s2 = nullptr;
        TCutG* cut_x2_AoQs1s2 = nullptr;

        TCutG* cut_Z41_AoQs2s4 = nullptr; 
        TCutG* cut_Z42_AoQs2s4 = nullptr;
        TCutG* cut_Z41_Z42 = nullptr;
        TCutG* cut_x2_AoQs2s4 = nullptr;
        TCutG* cut_x4_AoQs2s4 = nullptr;
        TCutG* cut_dEdegZ41_Z41 = nullptr;
        TCutG* cut_sci42E_Z41 = nullptr;
        TCutG* cut_Z41_AoQs2s4_driftcorr = nullptr;

        TCutG* cut_Z21_Z41 = nullptr;

    public:
        ClassDef(FrsGate, 1)
};

#endif