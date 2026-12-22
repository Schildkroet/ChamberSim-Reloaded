/*
 * This file is part of ChamberSim Reloaded.
 *
 * Copyright (C) 2026 Schildkroet
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

// Generated from a sample load of the original program: the input fields of a load file with their
// units, types and descriptions, in file order. Used to create new loads in the same format.
#pragma once

namespace csr::spec
{

struct Field
{
    const char *name;
    const char *unit;
    const char *type;
    const char *descr;
};

inline constexpr Field kCaliber[] = {
    {"CaliberName", "", "string", "caliber name"},
    {"oal", "mm", "decimal", "cartridge overall length"},
    {"caselen", "mm", "decimal", "case length"},
    {"casevol", "cm3", "decimal", "case volume"},
    {"Dz", "mm", "decimal", "groove caliber"},
    {"Aeff", "mm2", "decimal", "effektive area"},
    {"pMaxZul", "bar", "decimal", "maximum allowed pressure"},
    {"method", "", "string", "cartridge test method"},
    {"sebert", "", "decimal", "Sebert factor"},
    {"ps", "bar", "decimal", "initial gas pressure"},
    // this program's (not in the original's sample load, left out of the *.grtload export): primer type and the start pressure on top of it
    {"primer", "", "string", "primer"},
    {"psadd", "bar", "decimal", "additional start pressure (bullet, crimp, case)"},
    // psadd of the load as it was made or opened (hidden): the handgun start pressure counts changes of psadd and primer against it (solver.h)
    {"psref", "bar", "decimal", "reference additional start pressure"},
    // the cartridge's usual primer (hidden): its start pressure counts instead of a small pistol primer's (primerOffset_bar, loadbuilder.h)
    {"primerref", "", "string", "usual primer of the cartridge"},
    {"shotshell", "", "boolean", "true if shotshell"},
};

inline constexpr Field kGun[] = {
    {"GunName", "", "string", "gun name"},
    {"xe", "mm", "decimal", "barrel length"},
    {"twistlen", "mm", "decimal", "twist length"},
    {"mgun", "kg", "decimal", "gun weight"},
    {"gjump", "mm", "decimal", "bullet jump distance"},
    {"gjumpUnlock", "", "boolean", "unlocked bullet jump"},
};

inline constexpr Field kProjectile[] = {
    {"ProjectileName", "", "string", "projectile name"},
    {"mname", "", "string", "projectile manufacturer"},
    {"pname", "", "string", "projectile product name"},
    {"lotid", "", "string", "projectile lot-id"},
    {"Dbul", "mm", "decimal", "projectile diameter"},
    {"mp", "g", "decimal", "projectile weight"},
    {"gdepth", "mm", "decimal", "bullet seating depth"},
    {"glen", "mm", "decimal", "projectile overall length"},
    {"gpressure", "bar", "decimal", "initial gas pressure"},
    {"gtailh", "mm", "decimal", "projectile tail length"},
    {"gTailDiaA", "mm", "decimal", "projectile tail diameter A"},
    {"gTailDiaB", "mm", "decimal", "projectile tail diameter B"},
    {"gTailType", "", "decimal", "projectile base type"},
    {"g1bc", "", "decimal", "G1 ballistic coefficient"},
    {"g7bc", "", "decimal", "G7 ballistic coefficient"},
    {"gUBCS", "", "string", "UBCS-Code (Universal Bullet Classification Scheme)"},
    {"gfriction", "bar", "decimal", "special bullet resistance inside the barrel"},
    {"gfrictionUnlock", "", "boolean", "unlocked friction"},
    // this program's (left out of the *.grtload export): empty = jacketed, "lead" = cast or swaged lead without a jacket
    {"gmaterial", "", "string", "bullet material (jacketed or lead: cast, swaged)"},
    {"mode", "", "string", ""},
};

inline constexpr Field kPropellant[] = {
    {"mname", "", "string", "propellant manufacturer"},
    {"pname", "", "string", "propellant product name"},
    {"lotid", "", "string", "propellant lot-id"},
    {"Ba", "", "decimal", "vivacity coefficient"},
    {"Qex", "kJ/kg", "decimal", "specific explosive heat"},
    {"k", "", "decimal", "ratio of the specific heat of the powder gases"},
    {"a0", "", "decimal", "prog/deg coefficient"},
    {"a1", "", "decimal", "prog/deg coefficient"},
    {"z1", "", "decimal", "burn-up limit z1"},
    {"z2", "", "decimal", "burn-up limit z2"},
    {"eta", "cm3/kg", "decimal", "covolume of the powder gases"},
    {"pc", "kg/m3", "decimal", "material density"},
    {"pcd", "kg/m3", "decimal", "bulk density"},
    {"pt", "Cel", "decimal", "temperature normal"},
    {"tcc", "", "decimal", "cold temperature coefficient"},
    {"tch", "", "decimal", "hot temperature coefficient"},
    {"mc", "g", "decimal", "propellant mass"},
    {"laddercnt", "", "decimal", "ladder steps (1 to 10, below 2: disabled)"},
    {"laddermc", "g", "decimal", "ladder step propellant mass"},
    {"imageUuid", "", "string", "propellant picture uuid"},
    {"imageDetailUuid", "", "string", "propellant detail picture uuid"},
};

}  // namespace csr::spec
