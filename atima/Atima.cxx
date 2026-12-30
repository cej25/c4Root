#include "Atima.h"
#include "c4Logger.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include <utility>
#include <vector>

#ifdef WITH_ATIMA
#include "catima/catima.h"
#include "catima/material_database.h"

namespace
{
    // A fresh ATIMA calculation takes several ms, so the energies behind the materials are kept for each kind of ion,
    // in steps small enough for a straight line between them.
    constexpr double energy_step = 2; // MeV per nucleon
    constexpr int energy_steps = 750;
    constexpr double min_energy_after = 50; // below this it is not close enough to a straight line
}

struct Atima::Materials
{
    std::vector<catima::Material> layers;
    std::map<std::pair<int, int>, std::vector<double>> energies_after; // (mass, charge) -> behind the materials, for each step

    std::vector<double> Calculate(int mass, int charge, std::vector<double> energies) const
    {
        const catima::Projectile ion(mass, charge);
        for (const auto& layer : layers) energies = catima::energy_out(ion, energies, layer);
        return energies;
    }
};

bool Atima::Available() { return true; }

Atima::Atima(const std::string& materials_file) : materials(new Materials)
{
    static const std::map<std::string, catima::material> compounds = {
        {"Air", catima::material::Air}, {"P10", catima::material::P10},
        {"Mylar", catima::material::Mylar}, {"Kapton", catima::material::Kapton}};

    std::ifstream file(materials_file);
    if (file.fail()) c4LOG(fatal, "Could not open the ATIMA materials file: " + materials_file);

    std::string line;
    while (std::getline(file, line))
    {
        const auto first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos || line[first] == '#') continue;

        std::istringstream iss(line);
        std::string name, composition;
        double thickness = 0, density = 0;
        iss >> name >> thickness >> density >> composition;

        catima::Material material;
        bool good = !iss.fail() && thickness > 0 && density > 0;
        if (const auto compound = compounds.find(composition); compound != compounds.end())
        {
            material = catima::get_compound(compound->second);
        }
        else
        {
            std::istringstream elements(line);
            std::string skip;
            elements >> skip >> skip >> skip;
            double mass, atoms;
            int charge, n = 0;
            while (good && !(elements >> std::ws).eof())
            {
                good = static_cast<bool>(elements >> mass >> charge >> atoms) && mass > 0 && charge > 0 && atoms > 0;
                if (good) { material.add_element(mass, charge, atoms); n++; }
            }
            good = good && n > 0;
        }
        if (!good) c4LOG(fatal, "Bad line in the ATIMA materials file " + materials_file + ": " + line);
        materials->layers.push_back(material.density(density).thickness(thickness));
    }
    c4LOG(info, "ATIMA materials file: " + materials_file);
}

double Atima::EnergyAfter(int mass, int charge, double energy) const
{
    if (mass < 1 || charge < 1 || !(energy > 0) || !std::isfinite(energy)) return 0;

    const int step = energy / energy_step;
    if (step + 1 < energy_steps)
    {
        auto& after = materials->energies_after[{mass, charge}];
        if (after.empty())
        {
            std::vector<double> before(energy_steps);
            for (int i = 0; i < energy_steps; i++) before[i] = i * energy_step;
            after = materials->Calculate(mass, charge, before);
        }
        if (after[step] > min_energy_after) return after[step] + (energy / energy_step - step) * (after[step + 1] - after[step]);
    }
    // Faster than the table, or slow behind the materials
    return std::max(0., materials->Calculate(mass, charge, {energy})[0]);
}

#else

struct Atima::Materials {};

bool Atima::Available() { return false; }

Atima::Atima(const std::string&)
{
    c4LOG(fatal, "c4Root was built without ATIMA. Build it with -DWITH_ATIMA=ON.");
}

double Atima::EnergyAfter(int, int, double) const { return 0; }

#endif

Atima::~Atima() = default;
