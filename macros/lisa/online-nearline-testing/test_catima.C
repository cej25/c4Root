#include <TROOT.h>
#include <cstdlib>
#include <iostream>
#include <string>

// Energies of an ion before and after the materials between SC21 and LISA. Needs c4Root built with -DWITH_ATIMA=ON.
void test_catima(int mass = 107, int charge = 47)
{
    if (!Atima::Available())
    {
        std::cout << "c4Root was built without ATIMA. Run CMake with -DWITH_ATIMA=ON." << std::endl;
        return;
    }

    const Atima materials(std::string(std::getenv("VMCWORKDIR")) + "/config/shiyan/lisa/Atima_Materials_shiyan.txt");
    for (double energy : {200., 300., 400., 500., 600.})
        std::cout << energy << " MeV/u before, " << materials.EnergyAfter(mass, charge, energy) << " MeV/u after" << std::endl;
}
