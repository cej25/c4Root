#ifndef ATIMA_H
#define ATIMA_H

#include <memory>
#include <string>

// Energy loss of an ion in a stack of materials, from ATIMA (the CATIMA library, https://github.com/hrosiak/catima).
// Only works when c4Root is built with -DWITH_ATIMA=ON. The materials come from a file, one per line in beam order:
//   name  thickness(g/cm2)  density(g/cm3)  composition
// where composition is Air, P10, Mylar, Kapton, or "A Z atoms" for each element, e.g. 1 1 10  12 6 9.
class Atima
{
    public:
        explicit Atima(const std::string& materials_file);
        ~Atima();

        static bool Available();

        // Energies in MeV per nucleon. 0 if the ion stops in the materials, or for a mass, charge or energy below 1, 1, 0.
        double EnergyAfter(int mass, int charge, double energy) const;

    private:
        struct Materials; // keeps CATIMA out of this header
        std::unique_ptr<Materials> materials;
};

#endif
