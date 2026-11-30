// Chemfiles, a modern library for chemistry file reading and writing
// Copyright (C) Guillaume Fraux and contributors -- BSD license

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include <array>
#include <string>
#include <vector>
#include <string_view>

#include "chemfiles/Property.hpp"
#include "chemfiles/error_fmt.hpp"
#include "chemfiles/external/optional.hpp"
#include "chemfiles/parse.hpp"
#include "chemfiles/types.hpp"
#include "chemfiles/unreachable.hpp"
#include "chemfiles/utils.hpp"
#include "chemfiles/warnings.hpp"

#include "chemfiles/File.hpp"
#include "chemfiles/FormatMetadata.hpp"
#include "chemfiles/Frame.hpp"
#include "chemfiles/UnitCell.hpp"

#include "chemfiles/formats/LAMMPSTrajectory.hpp"

using namespace chemfiles;

template <> const FormatMetadata& chemfiles::format_metadata<LAMMPSTrajectoryFormat>() {
    static FormatMetadata metadata;
    metadata.name = "LAMMPS";
    metadata.extension = ".lammpstrj";
    metadata.description = "LAMMPS text trajectory format";
    metadata.reference = "https://lammps.sandia.gov/doc/dump.html";

    metadata.read = true;
    metadata.write = true;
    metadata.memory = true;

    metadata.positions = true;
    metadata.velocities = true;
    metadata.unit_cell = true;
    metadata.atoms = true;
    metadata.bonds = false;
    metadata.residues = false;
    return metadata;
}

using chemfiles::details::is_lower_triangular;

static optional<std::string_view> get_item(std::string_view line) {
    auto splitted = split(line, ':');
    if (splitted.size() != 2 || trim(splitted[0]) != "ITEM") {
        return nullopt;
    }
    return trim(splitted[1]);
}

// The fields of a general triclinic box header or row: runs of spaces and tabs separate them
static std::vector<std::string_view> box_fields(std::string_view text) {
    const std::string_view blanks = " \t";
    std::vector<std::string_view> fields;
    auto begin = text.find_first_not_of(blanks);
    while (begin != std::string_view::npos) {
        auto end = text.find_first_of(blanks, begin);
        fields.push_back(text.substr(begin, end - begin));
        if (end == std::string_view::npos) {
            break;
        }
        begin = text.find_first_not_of(blanks, end);
    }
    return fields;
}

// "BOX BOUNDS abc origin ..." is a general triclinic box (dump_modify triclinic/general). As for
// every box header, "BOX BOUNDS" is followed by a space; the names and flags after it may be
// separated by runs of spaces and tabs.
static bool is_general_triclinic_bounds(std::string_view item) {
    if (item.substr(0, 10) != "BOX BOUNDS") {
        return false;
    }
    auto fields = box_fields(item.substr(10));
    return fields.size() >= 2 && fields[0] == "abc" && fields[1] == "origin";
}

// The unit vector along v. v is scaled by its largest component first, so that edges of any
// size neither underflow nor overflow when their lengths are squared.
static Vector3D unit_vector(const Vector3D& v) {
    double scale = std::max({std::abs(v[0]), std::abs(v[1]), std::abs(v[2])});
    if (scale == 0.0) {
        throw format_error("general triclinic box has a zero-length edge vector");
    }
    auto scaled = Vector3D(v[0] / scale, v[1] / scale, v[2] / scale);
    return scaled * (1.0 / scaled.norm());
}

// Rotation from the frame of a general triclinic box to the restricted frame of its cell
// (LAMMPS "Howto triclinic"): e1 is along A, e2 is in the plane of A and B, and e3 = e1 x e2.
// The rows of the rotation are e1, e2 and e3. The box must be right-handed (a positive
// volume, as LAMMPS requires) and not degenerate. Two guards reject degenerate boxes: A and B
// are parallel when the sine of their angle is at most 1e-8, and the box is coplanar when its
// volume, in units of the edge lengths, is at most 1e-12 (round-off size).
static Matrix3D general_to_restricted(const Vector3D& a, const Vector3D& b, const Vector3D& c) {
    for (const auto* edge : {&a, &b, &c}) {
        if (!std::isfinite((*edge)[0]) || !std::isfinite((*edge)[1]) ||
            !std::isfinite((*edge)[2])) {
            throw format_error("general triclinic box has non-finite edge vectors");
        }
    }
    auto unit_a = unit_vector(a);
    auto unit_b = unit_vector(b);
    auto unit_c = unit_vector(c);
    if (cross(unit_a, unit_b).norm() <= 1e-8) {
        throw format_error("general triclinic box edge vectors A and B are parallel");
    }
    double volume = dot(unit_a, cross(unit_b, unit_c));
    if (std::abs(volume) <= 1e-12) {
        throw format_error("general triclinic box edge vectors are coplanar");
    }
    if (volume < 0.0) {
        throw format_error("general triclinic box must be right-handed");
    }

    // Gram-Schmidt on the unit vectors, twice, so that e2 is orthogonal to e1 to round-off
    auto e1 = unit_a;
    auto e2 = unit_b;
    for (size_t pass = 0; pass < 2; ++pass) {
        e2 = e2 - e1 * dot(e2, e1);
        e2 = e2 * (1.0 / e2.norm());
    }
    auto e3 = cross(e1, e2);

    auto rotation = Matrix3D::unit();
    for (size_t j = 0; j < 3; ++j) {
        rotation[0][j] = e1[j];
        rotation[1][j] = e2[j];
        rotation[2][j] = e3[j];
    }
    return rotation;
}

std::array<double, 3> LAMMPSTrajectoryFormat::read_cell(
    Frame& frame, optional<Matrix3D>& general_rotation
) {
    general_rotation = nullopt;
    auto line = file_.readline();
    auto item = get_item(line);
    try {
        if (!item) {
            throw format_error("expected an ITEM entry in LAMMPS format, got '{}'", line);
        }
        if (is_general_triclinic_bounds(*item)) {
            // three rows of an edge vector and one component of the origin each
            std::array<Vector3D, 3> edges;
            std::array<double, 3> origin_general;
            for (size_t row = 0; row < 3; ++row) {
                line = file_.readline();
                auto values = box_fields(line);
                if (values.size() != 4) {
                    throw format_error(
                        "incomplete box dimensions in LAMMPS format, expected 4 but got {}",
                        values.size());
                }
                edges[row] = Vector3D(
                    parse<double>(values[0]), parse<double>(values[1]), parse<double>(values[2])
                );
                origin_general[row] = parse<double>(values[3]);
            }

            for (double value : origin_general) {
                if (!std::isfinite(value)) {
                    throw format_error("general triclinic box has a non-finite origin");
                }
            }
            auto rotation = general_to_restricted(edges[0], edges[1], edges[2]);
            auto a = rotation * edges[0];
            auto b = rotation * edges[1];
            auto c = rotation * edges[2];
            auto matrix = Matrix3D::unit();
            matrix[0][0] = a[0];
            matrix[1][0] = b[0];
            matrix[1][1] = b[1];
            matrix[2][0] = c[0];
            matrix[2][1] = c[1];
            matrix[2][2] = c[2];
            frame.set_cell(UnitCell(matrix));
            general_rotation = rotation;

            // the box corner is the origin, which stays in place; keep the general box
            // as it is in the file, for the caller
            frame.set("lammps_general_a", edges[0]);
            frame.set("lammps_general_b", edges[1]);
            frame.set("lammps_general_c", edges[2]);
            frame.set(
                "lammps_general_origin",
                Vector3D(origin_general[0], origin_general[1], origin_general[2])
            );
            return origin_general;
        }

        auto splitted = split(*item, ' ');
        if (splitted[0] == "BOX" && splitted[1] == "BOUNDS") {
            auto matrix = Matrix3D::unit();
            std::array<double, 3> origin;
            auto shape = UnitCell::ORTHORHOMBIC;
            if (splitted.size() >= 5 && (*item).find("xy xz yz") != std::string_view::npos) {
                shape = UnitCell::TRICLINIC;
            }
            line = file_.readline();
            splitted = split(line, ' ');
            if ((shape == UnitCell::ORTHORHOMBIC && splitted.size() != 2) ||
                (shape == UnitCell::TRICLINIC && splitted.size() != 3)) {
                size_t expected_dims = (shape == UnitCell::ORTHORHOMBIC) ? 2 : 3;
                throw format_error(
                    "incomplete box dimensions in LAMMPS format, expected {} but got {}",
                    expected_dims, splitted.size());
            }
            double xlo = parse<double>(splitted[0]);
            double xhi = parse<double>(splitted[1]);
            matrix[0][0] = xhi - xlo;
            origin[0] = xlo;
            if (shape == UnitCell::TRICLINIC) {
                matrix[1][0] = parse<double>(splitted[2]);
            }

            line = file_.readline();
            splitted = split(line, ' ');
            if ((shape == UnitCell::ORTHORHOMBIC && splitted.size() != 2) ||
                (shape == UnitCell::TRICLINIC && splitted.size() != 3)) {
                size_t expected_dims = (shape == UnitCell::ORTHORHOMBIC) ? 2 : 3;
                throw format_error(
                    "incomplete box dimensions in LAMMPS format, expected {} but got {}",
                    expected_dims, splitted.size());
            }
            double ylo = parse<double>(splitted[0]);
            double yhi = parse<double>(splitted[1]);
            matrix[1][1] = yhi - ylo;
            origin[1] = ylo;
            if (shape == UnitCell::TRICLINIC) {
                matrix[2][0] = parse<double>(splitted[2]);
            }

            line = file_.readline();
            splitted = split(line, ' ');
            if ((shape == UnitCell::ORTHORHOMBIC && splitted.size() != 2) ||
                (shape == UnitCell::TRICLINIC && splitted.size() != 3)) {
                size_t expected_dims = (shape == UnitCell::ORTHORHOMBIC) ? 2 : 3;
                throw format_error(
                    "incomplete box dimensions in LAMMPS format, expected {} but got {}",
                    expected_dims, splitted.size());
            }
            double zlo = parse<double>(splitted[0]);
            double zhi = parse<double>(splitted[1]);
            matrix[2][2] = zhi - zlo;
            origin[2] = zlo;
            if (shape == UnitCell::TRICLINIC) {
                matrix[2][1] = parse<double>(splitted[2]);
            }

            auto cell = UnitCell(matrix);
            frame.set_cell(cell);
            return origin;
        } else {
            throw format_error("missing 'BOX BOUNDS' item in LAMMPS format");
        }
    } catch (const Error& e) {
        throw format_error("can not read box header in LAMMPS format: {}", e.what());
    }
}

/// LAMMPS is able to dump various per-atom properties and arbitrary user-defined
/// variables
enum lammps_atom_attr_t: std::uint8_t {
    // other possible attributes that are not important for chemfiles
    CUSTOM,
    // atom ID
    ATOMID,
    // atom type
    TYPE,
    // name of atom element
    ELEMENT,
    // atom mass
    MASS,
    // unscaled atom coordinates
    POSX,
    POSY,
    POSZ,
    // scaled atom coordinates
    POSXS,
    POSYS,
    POSZS,
    // unwrapped atom coordinates
    POSXU,
    POSYU,
    POSZU,
    // scaled unwrapped atom coordinates
    POSXSU,
    POSYSU,
    POSZSU,
    // box image that the atom is in
    IMGX,
    IMGY,
    IMGZ,
    // atom velocities
    VELX,
    VELY,
    VELZ,
    // atom charge
    CHARGE,
};

// LAMMPS is able to dump the atomic positions in multiple formats
// multiple of these representations might be present simultaneously in a frame
// possible representations of the atomic positions
enum lammps_position_representation_t: std::uint8_t {
    // no atomic positions in frame
    NOPOS,
    // wrapped positions as x,y,z
    WRAPPED,
    // scaled positions as xs,ys,zs
    SCALED,
    // unwrapped positions as xu,yu,zu
    UNWRAPPED,
    // scaled unwrapped positions as xsu,ysu,zsu
    SCALED_UNWRAPPED,
};

static lammps_atom_attr_t attribute_from_str(std::string_view attr_str) {
    if (attr_str == "id") {
        return ATOMID;
    } else if (attr_str == "type") {
        return TYPE;
    } else if (attr_str == "element") {
        return ELEMENT;
    } else if (attr_str == "mass") {
        return MASS;
    } else if (attr_str == "x") {
        return POSX;
    } else if (attr_str == "y") {
        return POSY;
    } else if (attr_str == "z") {
        return POSZ;
    } else if (attr_str == "xs") {
        return POSXS;
    } else if (attr_str == "ys") {
        return POSYS;
    } else if (attr_str == "zs") {
        return POSZS;
    } else if (attr_str == "xu") {
        return POSXU;
    } else if (attr_str == "yu") {
        return POSYU;
    } else if (attr_str == "zu") {
        return POSZU;
    } else if (attr_str == "xsu") {
        return POSXSU;
    } else if (attr_str == "ysu") {
        return POSYSU;
    } else if (attr_str == "zsu") {
        return POSZSU;
    } else if (attr_str == "ix") {
        return IMGX;
    } else if (attr_str == "iy") {
        return IMGY;
    } else if (attr_str == "iz") {
        return IMGZ;
    } else if (attr_str == "vx") {
        return VELX;
    } else if (attr_str == "vy") {
        return VELY;
    } else if (attr_str == "vz") {
        return VELZ;
    } else if (attr_str == "q") {
        return CHARGE;
    } else {
        return CUSTOM;
    }
}

struct AtomField {
    std::string name;
    lammps_atom_attr_t kind;
};

// The number of distinct axes of the given kinds present in the file: a column repeated in
// the file counts once, so that `x y x` is not a complete position
static size_t distinct_axes(
    const std::vector<AtomField>& fields, std::initializer_list<lammps_atom_attr_t> kinds
) {
    size_t found = 0;
    for (auto kind : kinds) {
        auto same_kind = [kind](const AtomField& field) { return field.kind == kind; };
        found += std::any_of(fields.begin(), fields.end(), same_kind) ? 1 : 0;
    }
    return found;
}

// The position representation of a general triclinic dump. A representation is used only when
// its three distinct axes are all in the file, and the first complete one is taken in the order
// detect_best_pos_representation prefers: unwrapped, scaled unwrapped, wrapped, scaled.
static lammps_position_representation_t
general_pos_representation(const std::vector<AtomField>& fields) {
    auto unwrapped = distinct_axes(fields, {POSXU, POSYU, POSZU});
    auto scaled_unwrapped = distinct_axes(fields, {POSXSU, POSYSU, POSZSU});
    auto wrapped = distinct_axes(fields, {POSX, POSY, POSZ});
    auto scaled = distinct_axes(fields, {POSXS, POSYS, POSZS});
    if (unwrapped + scaled_unwrapped + wrapped + scaled == 0) {
        return NOPOS;
    }
    if (unwrapped == 3) {
        return UNWRAPPED;
    }
    if (scaled_unwrapped == 3) {
        return SCALED_UNWRAPPED;
    }
    if (wrapped == 3) {
        return WRAPPED;
    }
    if (scaled == 3) {
        return SCALED;
    }
    throw format_error(
        "general triclinic LAMMPS dump has no complete set of positions: x y z, xu yu zu, xs ys "
        "zs or xsu ysu zsu, each with its three distinct axes"
    );
}

static lammps_position_representation_t
detect_best_pos_representation(const std::vector<AtomField>& fields) {
    int wrapped_count = 0;
    int scaled_count = 0;
    int unwrapped_count = 0;
    int scaled_unwrapped_count = 0;
    for (const auto& atom_field : fields) {
        switch (atom_field.kind) {
        case POSX:
        case POSY:
        case POSZ:
            ++wrapped_count;
            break;
        case POSXS:
        case POSYS:
        case POSZS:
            ++scaled_count;
            break;
        case POSXU:
        case POSYU:
        case POSZU:
            ++unwrapped_count;
            break;
        case POSXSU:
        case POSYSU:
        case POSZSU:
            ++scaled_unwrapped_count;
            break;
        default:
            break;
        }
    }
    // choose the coordinate style that is defined for the most dimensions
    // prefer unwrapped coordinates over wrapped coordinates
    // and prefer non-scaled coordinates over scaled coordinates
    if (wrapped_count == 0 && scaled_count == 0 && unwrapped_count == 0 &&
        scaled_unwrapped_count == 0) {
        // no positions defined
        return NOPOS;
    } else if (unwrapped_count >= scaled_unwrapped_count && unwrapped_count >= wrapped_count &&
               unwrapped_count >= scaled_count) {
        return UNWRAPPED;
    } else if (scaled_unwrapped_count >= wrapped_count && scaled_unwrapped_count >= scaled_count) {
        return SCALED_UNWRAPPED;
    } else if (wrapped_count >= scaled_count) {
        return WRAPPED;
    } else {
        return SCALED;
    }
}

static void unwrap(Vector3D& position, std::array<int, 3>& image, Matrix3D& matrix) {
    // unwrap coordinates by using image data
    position[0] += image[0] * matrix[0][0] + image[1] * matrix[1][0] + image[2] * matrix[2][0];
    position[1] += image[1] * matrix[1][1] + image[2] * matrix[2][1];
    position[2] += image[2] * matrix[2][2];
}

void LAMMPSTrajectoryFormat::read_next(Frame& frame) {
    auto item = get_item(file_.readline());
    if (!item) {
        throw format_error("can not read next step as LAMMPS format: expected an ITEM entry");
    }
    if (*item == "UNITS") { // optional
        frame.set("lammps_units", std::string(trim(file_.readline())));
        item = get_item(file_.readline());
        if (!item) {
            throw format_error("can not read next step as LAMMPS format: expected an ITEM entry");
        }
    }
    if (*item == "TIME") { // optional
        double time = parse<double>(trim(file_.readline()));
        frame.set("time", time);
        item = get_item(file_.readline());
        if (!item) {
            throw format_error("can not read next step as LAMMPS format: expected an ITEM entry");
        }
    }

    if (*item == "TIMESTEP") {
        int64_t timestep = parse<int64_t>(trim(file_.readline()));
        frame.set("simulation_step", timestep);
    } else {
        throw format_error("can not read next step as LAMMPS format: expected 'TIMESTEP' got '{}'",
                           *item);
    }

    size_t natoms = 0;
    item = get_item(file_.readline());
    if (item && *item == "NUMBER OF ATOMS") {
        int64_t lmp_natoms = parse<int64_t>(trim(file_.readline()));
        natoms = static_cast<size_t>(lmp_natoms);
    } else {
        throw format_error("can not read next step as LAMMPS format: expected "
                           "'NUMBER OF ATOMS' got '{}'",
                           *item);
    }

    // LAMMPS can have boxes that do not use (0,0,0) as origin
    optional<Matrix3D> general_rotation;
    auto origin = read_cell(frame, general_rotation);

    item = get_item(file_.readline());
    if (!item) {
        throw format_error("can not read next step as LAMMPS format: expected an ITEM entry");
    }
    auto atoms_item = split(*item, ' ');
    if (atoms_item.empty() || atoms_item[0] != "ATOMS") {
        throw format_error("can not read next step as LAMMPS format: expected 'ATOMS' got '{}'",
                           *item);
    }
    std::vector<AtomField> fields;
    fields.reserve(atoms_item.size() - 1);
    optional<size_t> atomid_column = nullopt;
    std::vector<bool> duplicate_check;
    optional<std::vector<std::array<int, 3>>> images = nullopt;
    for (size_t i = 1; i < atoms_item.size(); ++i) {
        auto attr = attribute_from_str(atoms_item[i]);
        if (attr == ATOMID) {
            atomid_column = i - 1;
            duplicate_check = std::vector<bool>(natoms, false);
        }
        if (attr == VELX || attr == VELY || attr == VELZ) {
            frame.add_velocities();
        }
        if (attr == IMGX || attr == IMGY || attr == IMGZ) {
            images = std::vector<std::array<int, 3>>(natoms, {0, 0, 0});
        }
        fields.push_back({std::string(atoms_item[i]), attr});
    }
    lammps_position_representation_t use_pos_repr = detect_best_pos_representation(fields);
    if (general_rotation) {
        use_pos_repr = general_pos_representation(fields);
    }

    frame.resize(natoms);
    auto positions = frame.positions();
    auto velocities = frame.velocities();

    for (size_t i = 0; i < natoms; ++i) {
        auto line = file_.readline();
        auto splitted = split(line, ' ');
        if (splitted.size() != fields.size()) {
            throw format_error(
                "LAMMPS atom line has wrong number of fields: expected {} got {}",
                fields.size(), splitted.size()
            );
        }

        size_t atomid = i;
        if (atomid_column) {
            // LAMMPS uses atom IDs that start with 1
            atomid = parse<size_t>(splitted[*atomid_column]);
            assert(atomid > 0);
            --atomid; // the frame uses zero-based indices
            assert(duplicate_check.size() == natoms);
            if (duplicate_check[atomid]) {
                throw format_error(
                    "found atoms with the same ID in LAMMPS format: {} is already present",
                    atomid + 1);
            }
            duplicate_check[atomid] = true;
        }

        auto& atom = frame[atomid];
        for (size_t j = 0; j < fields.size(); ++j) {
            switch (fields[j].kind) {
            case TYPE:
                atom.set_type(std::string(splitted[j]));
                break;
            case ELEMENT:
                atom.set_name(std::string(splitted[j]));
                break;
            case MASS:
                atom.set_mass(parse<double>(splitted[j]));
                break;
            case POSX:
                if (use_pos_repr == WRAPPED) {
                    positions[atomid][0] = parse<double>(splitted[j]);
                }
                break;
            case POSY:
                if (use_pos_repr == WRAPPED) {
                    positions[atomid][1] = parse<double>(splitted[j]);
                }
                break;
            case POSZ:
                if (use_pos_repr == WRAPPED) {
                    positions[atomid][2] = parse<double>(splitted[j]);
                }
                break;
            case POSXS:
                if (use_pos_repr == SCALED) {
                    // store scaled position (same for POSYS and POSZS)
                    // transform at the end when all three coordinates are known
                    positions[atomid][0] = parse<double>(splitted[j]);
                }
                break;
            case POSYS:
                if (use_pos_repr == SCALED) {
                    positions[atomid][1] = parse<double>(splitted[j]);
                }
                break;
            case POSZS:
                if (use_pos_repr == SCALED) {
                    positions[atomid][2] = parse<double>(splitted[j]);
                }
                break;
            case POSXU:
                if (use_pos_repr == UNWRAPPED) {
                    positions[atomid][0] = parse<double>(splitted[j]);
                }
                break;
            case POSYU:
                if (use_pos_repr == UNWRAPPED) {
                    positions[atomid][1] = parse<double>(splitted[j]);
                }
                break;
            case POSZU:
                if (use_pos_repr == UNWRAPPED) {
                    positions[atomid][2] = parse<double>(splitted[j]);
                }
                break;
            case POSXSU:
                if (use_pos_repr == SCALED_UNWRAPPED) {
                    // store scaled position (same for POSYSU and POSZSU)
                    // transform at the end when all three coordinates are known
                    positions[atomid][0] = parse<double>(splitted[j]);
                }
                break;
            case POSYSU:
                if (use_pos_repr == SCALED_UNWRAPPED) {
                    positions[atomid][1] = parse<double>(splitted[j]);
                }
                break;
            case POSZSU:
                if (use_pos_repr == SCALED_UNWRAPPED) {
                    positions[atomid][2] = parse<double>(splitted[j]);
                }
                break;
            case IMGX:
                assert(images);
                (*images)[atomid][0] = parse<int>(splitted[j]);
                break;
            case IMGY:
                assert(images);
                (*images)[atomid][1] = parse<int>(splitted[j]);
                break;
            case IMGZ:
                assert(images);
                (*images)[atomid][2] = parse<int>(splitted[j]);
                break;
            case VELX:
                assert(velocities);
                (*velocities)[atomid][0] = parse<double>(splitted[j]);
                break;
            case VELY:
                assert(velocities);
                (*velocities)[atomid][1] = parse<double>(splitted[j]);
                break;
            case VELZ:
                assert(velocities);
                (*velocities)[atomid][2] = parse<double>(splitted[j]);
                break;
            case CHARGE: {
                double charge = parse<double>(splitted[j]);
                atom.set_charge(charge);
            } break;
            case ATOMID:
                break;
            case CUSTOM:
                try {
                    // LAMMPS should always write double values
                    atom.set(fields[j].name, parse<double>(splitted[j]));
                } catch (const Error&) {
                    // use the string value as fallback
                    atom.set(fields[j].name, std::string(splitted[j]));
                }
                break;
            default:
                unreachable();
            }
        }
    }

    // General triclinic files give the Cartesian vectors in the general frame. The box corner
    // stays at the origin: P_restricted = O + R (P_general - O), and velocities are rotated.
    // A vector can only be rotated as a whole, so its three components must all be present,
    // and when a position or a velocity is not in the file, it is left as upstream leaves it.
    // Scaled positions are measured from the corner, so they need no rotation.
    if (general_rotation) {
        auto velocity = distinct_axes(fields, {VELX, VELY, VELZ});
        if (velocity > 0 && velocity < 3) {
            throw format_error(
                "general triclinic LAMMPS dump has incomplete velocities: vx, vy and vz are all "
                "needed to rotate them"
            );
        }

        const auto& rotation = *general_rotation;
        auto corner = Vector3D(origin[0], origin[1], origin[2]);
        if (use_pos_repr == WRAPPED || use_pos_repr == UNWRAPPED) {
            for (size_t i = 0; i < natoms; ++i) {
                positions[i] = corner + rotation * (positions[i] - corner);
            }
        }
        if (velocity == 3) {
            for (size_t i = 0; i < natoms; ++i) {
                (*velocities)[i] = rotation * (*velocities)[i];
            }
        }
    }

    if (use_pos_repr == SCALED || use_pos_repr == SCALED_UNWRAPPED) {
        // all atoms currently know their scales position
        // transform the scaled coordinates to a non-scaled representation
        auto matrix = frame.cell().matrix();
        for (size_t i = 0; i < natoms; ++i) {
            // x = xlo + xs * (xhi - xlo) + ys * xy + zs * xz
            positions[i][0] = origin[0] + positions[i][0] * matrix[0][0] +
                              positions[i][1] * matrix[1][0] + positions[i][2] * matrix[2][0];
            // y = ylo + ys * (yhi - ylo) + z * yz
            positions[i][1] =
                origin[1] + positions[i][1] * matrix[1][1] + positions[i][2] * matrix[2][1];
            // z = zlo + zs * (zhi - zlo)
            positions[i][2] = origin[2] + positions[i][2] * matrix[2][2];
            if (images && use_pos_repr != SCALED_UNWRAPPED) {
                // unwrap coordinates by using image data
                unwrap(positions[i], (*images)[i], matrix);
            }
        }
    } else if (images && use_pos_repr != UNWRAPPED) {
        // unwrap coordinates by using image data
        auto matrix = frame.cell().matrix();
        for (size_t i = 0; i < natoms; ++i) {
            unwrap(positions[i], (*images)[i], matrix);
        }
    }

    if (use_pos_repr == UNWRAPPED || use_pos_repr == SCALED_UNWRAPPED || images) {
        frame.set("is_unwrapped", true);
    }
    else {
        frame.set("is_unwrapped", false);
    }
}

static optional<size_t> parse_lammps_type(const std::string& type_str) {
    if (type_str.empty()) {
        return nullopt;
}
    try {
        int type = parse<int>(type_str);
        if (type > 0) {
            return static_cast<size_t>(type);
        }
    } catch (const Error&) {  // NOLINT(bugprone-empty-catch)
        // parsing errors indicate invalid types
    }
    return nullopt;
}

void LAMMPSTrajectoryFormat::write_next(const Frame& frame) {
    // use angstrom and femtosecond as default
    file_.print("ITEM: UNITS\n{:s}\n",
                frame.get<Property::STRING>("lammps_units").value_or("real"));
    if (frame.get("time")) {
        file_.print("ITEM: TIME\n{:.16g}\n", (*frame.get("time")).as_double());
    }

    auto step = frame.get("simulation_step").value_or(frame.index()).as_double();
    file_.print("ITEM: TIMESTEP\n{:d}\n", static_cast<uint64_t>(step));
    file_.print("ITEM: NUMBER OF ATOMS\n{:d}\n", frame.size());

    const auto& cell = frame.cell();
    if (cell.shape() == UnitCell::ORTHORHOMBIC || cell.shape() == UnitCell::INFINITE) {
        file_.print("ITEM: BOX BOUNDS pp pp pp\n");
        auto lengths = cell.lengths();
        // print zeros if the cell is infinite, this line is still required
        file_.print("{:-1.12e} {:-1.12e}\n", 0.0, lengths[0]);
        file_.print("{:-1.12e} {:-1.12e}\n", 0.0, lengths[1]);
        file_.print("{:-1.12e} {:-1.12e}\n", 0.0, lengths[2]);
    } else { // Triclinic
        const auto& matrix = cell.matrix();
        if (!is_lower_triangular(matrix)) {
            throw format_error("unsupported triclinic but non lower-triangular cell "
                               "matrix in LAMMPS writer");
        }
        file_.print("ITEM: BOX BOUNDS xy xz yz pp pp pp\n");
        file_.print("{:-1.12e} {:-1.12e} {:-1.12e}\n", 0.0, matrix[0][0], matrix[1][0]);
        file_.print("{:-1.12e} {:-1.12e} {:-1.12e}\n", 0.0, matrix[1][1], matrix[2][0]);
        file_.print("{:-1.12e} {:-1.12e} {:-1.12e}\n", 0.0, matrix[2][2], matrix[2][1]);
    }

    bool has_names = false;
    for (size_t i = 0; i < frame.size(); ++i) {
        const auto& atom = frame[i];
        if (!atom.name().empty()) {
            has_names = true;
            break;
        }
    }

    const auto& positions = frame.positions();
    auto velocities = frame.velocities();
    file_.print("ITEM: ATOMS id xu yu zu type"); // write unwrapped positions
    if (has_names) {
        file_.print(" element");
    }
    file_.print(" mass q");
    if (velocities) {
        file_.print(" vx vy vz");
    }
    file_.print("\n");
    for (size_t i = 0; i < frame.size(); ++i) {
        const auto& atom = frame[i];
        // LAMMPS uses atom IDs that start with 1
        file_.print("{:d} {:g} {:g} {:g}", i + 1, positions[i][0], positions[i][1],
                    positions[i][2]);
        auto type = parse_lammps_type(atom.type());
        if (type && (min_numeric_type_ == 0 || *type <= min_numeric_type_)) {
            // a valid numeric type and no other invalid types encountered previously
            file_.print(" {:d}", *type);
            if (*type > max_numeric_type_) {
                max_numeric_type_ = *type;
            }
        } else {
            // use a generated numeric type because trajectory contains invalid types
            auto search = type_list_.find(atom.type());
            if (search != type_list_.end()) {
                // type has already a numeric type
                file_.print(" {:d}", search->second);
            } else {
                // a new type to generate a numeric type for
                min_numeric_type_ = max_numeric_type_;
                ++max_numeric_type_;
                type_list_.emplace(atom.type(), max_numeric_type_);
                file_.print(" {:d}", max_numeric_type_);
                warning("LAMMPS writer",
                        "trajectory with invalid types: generated type for '{}' is {}", atom.type(),
                        max_numeric_type_);
            }
        }
        if (has_names) {
            file_.print(" {:s}", atom.name());
        }
        file_.print(" {:g} {:g}", atom.mass(), atom.charge());
        if (velocities) {
            const auto& v = (*velocities)[i];
            file_.print(" {:g} {:g} {:g}", v[0], v[1], v[2]);
        }
        file_.print("\n");
    }
}

optional<uint64_t> LAMMPSTrajectoryFormat::forward() {
    auto position = file_.tellpos();
    size_t natoms = 0;

    auto line = file_.readline();
    if (trim(line).empty() || file_.eof()) {
        // no more data to read, so give up here
        return nullopt;
    }
    auto item = get_item(line);
    while (!file_.eof() && (!item || *item != "NUMBER OF ATOMS")) {
        line = file_.readline();
        item = get_item(line);
    }
    if (!item || *item != "NUMBER OF ATOMS") {
        throw format_error(
            "could not find 'ITEM: NUMBER OF ATOMS' in LAMMPS trajectory"
        );
    }

    try {
        line = file_.readline();
        natoms = parse<size_t>(trim(line));
    } catch (const Error&) {
        throw format_error(
            "could not parse the number of atoms in '{}' for LAMMPS trajectory",
            line
        );
    }

    // read the box
    for (size_t i = 0; i < 4; ++i) {
        line = file_.readline();
        if (file_.eof()) {
            throw format_error(
                "could not read box data in LAMMPS trajectory: not enough lines in the file"
            );
        }

        if (i == 0) {
            item = get_item(line);
            if (!item || item->substr(0, 10) != "BOX BOUNDS") {
                throw format_error(
                    "expected 'ITEM: BOX BOUNDS' after the number of atoms in "
                    "LAMMPS trajectory, got '{}'", line
                );
            }
        }
    }

    line = file_.readline();
    item = get_item(line);
    if (!item || item->substr(0, 5) != "ATOMS") {
        throw format_error(
            "could not read atom header for LAMMPS trajectory in this line: '{}'",
            line
        );
    }

    for (size_t i = 0; i < natoms; ++i) {
        file_.readline();
        if (file_.eof()) {
            throw format_error(
                "this file does not contain enough lines in ATOMS section for LAMMPS trajectory"
            );
        }
    }

    return position;
}
