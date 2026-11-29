// Chemfiles, a modern library for chemistry file reading and writing
// Copyright (C) Guillaume Fraux and contributors -- BSD license
#include <cmath>
#include <string>

#include "catch.hpp"

#include "chemfiles.hpp"
#include "helpers.hpp"
using namespace chemfiles;

// {wrapped, scaled_wrapped, unwrapped, scaled_unwrapped}.lammpstrj
// are based on the same simulation and contain therefore the same unwrapped positions
static void check_pos_representation(Trajectory& file) {
    CHECK(file.size() == 11);

    Frame frame = file.read();
    CHECK(frame.size() == 7751);

    CHECK(frame.cell().shape() == UnitCell::ORTHORHOMBIC);
    CHECK(approx_eq(frame.cell().lengths(), Vector3D(35.7, 35.7, 92.82), 1e-2));
    CHECK(approx_eq(frame.cell().angles(), Vector3D(90.0, 90.0, 90.0), 1e-2));

    auto positions = frame.positions();
    CHECK(approx_eq(positions[5000], Vector3D(12.2614, 7.76219, -13.0444), 1e-3));
    CHECK(approx_eq(positions[7000], Vector3D(15.7755, 15.7059, 20.9502), 1e-3));

    auto velocities = *frame.velocities();
    CHECK(approx_eq(velocities[5000], Vector3D(-0.000273223, 0.000143908, -0.000557713), 1e-7));
    CHECK(approx_eq(velocities[7000], Vector3D(-0.000466344, 0.000701151, 0.000430329), 1e-7));

    CHECK(approx_eq(frame[5000].charge(), 0.5564));
    CHECK(frame[5000].type() == "2");
    CHECK(frame[5000].name() == "C");

    CHECK(frame.get("is_unwrapped").value().as_bool());

    frame = file.read_at(5);
    CHECK(frame.size() == 7751);

    positions = frame.positions();
    CHECK(approx_eq(positions[5000], Vector3D(4.33048, 4.23699, -2.29954), 1e-3));
    CHECK(approx_eq(positions[7000], Vector3D(15.9819, 21.1517, 8.12739), 1e-3));

    velocities = *frame.velocities();
    CHECK(approx_eq(velocities[5000], Vector3D(-0.00404259, -0.000939097, 0.0152453), 1e-7));
    CHECK(approx_eq(velocities[7000], Vector3D(0.00122365, 0.0100476, -0.0167459), 1e-7));

    CHECK(frame.get("is_unwrapped").value().as_bool());

    CHECK_THROWS_AS(file.read_at(11), FileError);
}

TEST_CASE("Read files in LAMMPS Atom format") {
    SECTION("Polymer") {
        auto file = Trajectory("data/lammps/polymer.lammpstrj");
        Frame frame = file.read();
        double eps = 1e-3;

        CHECK(frame.size() == 1714);
        auto positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D(51.8474, 100.348, 116.516), eps));
        // this one has a non zero image index (1 0 0)
        CHECK(approx_eq(positions[1189], Vector3D(116.829, 91.2404, 79.8858), eps));
        // this one has a non zero image index (2 1 -3)
        CHECK(approx_eq(positions[1327], Vector3D(173.311, 87.853, 109.417), eps));

        CHECK(frame.get("is_unwrapped").value().as_bool());
    }

    SECTION("NaCl") {
        auto file = Trajectory("data/lammps/nacl.lammpstrj");
        Frame frame = file.read();

        CHECK(frame.size() == 512);
        auto positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D(0.0, 0.0, 0.0), 1e-3));
        CHECK(approx_eq(positions[222], Vector3D(14.1005, 0.0, 8.4603), 1e-3));

        auto velocities = *frame.velocities();
        CHECK(approx_eq(velocities[0], Vector3D(-0.00258494, 0.00270859, -0.00314039), 1e-7));
        CHECK(approx_eq(velocities[222], Vector3D(-0.00466812, -0.00196397, -0.000147051), 1e-7));

        CHECK(!frame.get("is_unwrapped").value().as_bool());

        frame = file.read_at(5);
        CHECK(frame.size() == 512);
        positions = frame.positions();

        CHECK(approx_eq(positions[0], Vector3D(0.095924, -0.0222584, -0.0152489), 1e-3));
        CHECK(approx_eq(positions[222], Vector3D(14.0788, 0.0954186, 8.56453), 1e-3));

        frame = file.read_at(0); // read a previous step
        CHECK(frame.size() == 512);
        positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D(0.0, 0.0, 0.0), 1e-3));
        CHECK(approx_eq(positions[222], Vector3D(14.1005, 0.0, 8.4603), 1e-3));

        CHECK_THROWS_AS(file.read_at(6), FileError);
    }

    SECTION("Wrapped Coordinates") {
        auto file = Trajectory("data/lammps/wrapped.lammpstrj");
        check_pos_representation(file);
    }

    SECTION("Scaled Wrapped Coordinates") {
        auto file = Trajectory("data/lammps/scaled_wrapped.lammpstrj");
        check_pos_representation(file);
    }

    SECTION("Unrapped Coordinates") {
        auto file = Trajectory("data/lammps/unwrapped.lammpstrj");
        check_pos_representation(file);
    }

    SECTION("Scaled Unrapped Coordinates") {
        auto file = Trajectory("data/lammps/scaled_unwrapped.lammpstrj");
        check_pos_representation(file);
    }

    SECTION("Position Representation") {
        auto file = Trajectory("data/lammps/detect_best_pos_repr.lammpstrj");
        CHECK(file.size() == 5);

        Frame frame = file.read();
        CHECK(frame.size() == 854);
        CHECK(frame.index() == 0);
        CHECK(frame.get("simulation_step")->as_double() == 100000);
        CHECK(approx_eq((*frame.get("time")).as_double(), 25e9, 1e-6));
        auto positions = frame.positions();

        CHECK(approx_eq(positions[679], Vector3D(1.47679, -25.2886, 2.38234), 1e-3));
        CHECK(approx_eq(positions[764], Vector3D(-256.58, 117.368, 1.9654), 1e-3));

        CHECK(frame.get("is_unwrapped").value().as_bool());

        frame = file.read();
        CHECK(frame.size() == 854);
        CHECK(frame.index() == 1);
        CHECK(frame.get("simulation_step")->as_double() == 101000);
        CHECK(!frame.get("time"));
        positions = frame.positions();

        CHECK(frame.cell().shape() == UnitCell::ORTHORHOMBIC);
        CHECK(approx_eq(frame.cell().lengths(), Vector3D(60.0, 60.0, 250.0), 1e-2));
        CHECK(approx_eq(frame.cell().angles(), Vector3D(90.0, 90.0, 90.0), 1e-2));

        CHECK(approx_eq(positions[683], Vector3D(-43.3683, 322.948, 208.063), 1e-3));
        CHECK(approx_eq(positions[828], Vector3D(150.083, -135.113, 189.641), 1e-3));

        CHECK(frame.get("is_unwrapped").value().as_bool());

        frame = file.read();
        CHECK(frame.size() == 856);
        CHECK(frame.index() == 2);
        CHECK(frame.get("simulation_step")->as_double() == 102000);

        positions = frame.positions();
        CHECK(approx_eq(positions[747], Vector3D(-158.317, 142.593, 2.11392), 1e-3));
        CHECK(approx_eq(positions[799], Vector3D(224.784, -167.878, 39.3765), 1e-3));

        CHECK(frame.get("is_unwrapped").value().as_bool());

        frame = file.read();
        CHECK(frame.size() == 856);
        CHECK(frame.index() == 3);
        CHECK(frame.get("simulation_step")->as_double() == 103000);

        positions = frame.positions();
        CHECK(approx_eq(positions[735], Vector3D(67.2657, 30.0627, 2.1141), 1e-3));
        CHECK(approx_eq(positions[775], Vector3D(125.347, -82.3507, 46.611), 1e-3));

        CHECK(frame.get("is_unwrapped").value().as_bool());

        frame = file.read();
        CHECK(frame.size() == 856);
        CHECK(frame.index() == 4);
        CHECK(frame.get("simulation_step")->as_double() == 104000);

        positions = frame.positions();
        CHECK(approx_eq(positions[652], Vector3D(-188.131, 96.0777, 196.23), 1e-3));
        CHECK(approx_eq(positions[838], Vector3D(-33.6068, -50.5113, 209.306), 1e-3));

        CHECK(frame.get("is_unwrapped").value().as_bool());

        CHECK_THROWS_AS(file.read(), FileError);
    }

    SECTION("Atom Properties") {
        auto file = Trajectory("data/lammps/properties.lammpstrj");
        CHECK(file.size() == 4);

        Frame frame = file.read();
        CHECK(frame.size() == 4000);
        CHECK(frame.index() == 0);
        CHECK(frame.get("simulation_step")->as_double() == 0);
        CHECK(!frame.velocities());
        auto positions = frame.positions();

        CHECK(approx_eq(positions[390], Vector3D(10.4004,12.4805, 0.693361), 1e-3));
        CHECK(approx_eq(positions[789], Vector3D(10.4004,13.1739, 1.38672), 1e-3));

        CHECK(approx_eq(frame[390].get("c_stress[6]")->as_double(), -1.38816, 1e-3));
        CHECK(approx_eq(frame[390].get("v_sq_pos")->as_double(), 264.412, 1e-3));
        CHECK(approx_eq(frame[390].get("i_flag")->as_double(), 1.0, 1e-12));
        CHECK(approx_eq(frame[789].get("c_stress[1]")->as_double(), -59.7086, 1e-3));
        CHECK(approx_eq(frame[789].get("v_sq_pos")->as_double(), 283.642, 1e-3));
        CHECK(approx_eq(frame[789].get("i_flag")->as_double(), 0.0, 1e-12));

        CHECK(!frame.get("is_unwrapped").value().as_bool());

        frame = file.read_at(3);
        CHECK(frame.size() == 4000);
        CHECK(frame.index() == 3);
        CHECK(frame.get("simulation_step")->as_double() == 300);
        CHECK(!frame.velocities());
        positions = frame.positions();

        CHECK(approx_eq(positions[2988], Vector3D(9.71147, 5.5884, 9.71147), 1e-3));
        CHECK(approx_eq(positions[3905], Vector3D(9.01993, 10.4242, 12.4797), 1e-3));

        CHECK(approx_eq(frame[2988].get("c_stress[5]")->as_double(), 12.9949, 1e-3));
        CHECK(approx_eq(frame[2988].get("v_sq_pos")->as_double(), 219.855, 1e-3));
        CHECK(approx_eq(frame[2988].get("i_flag")->as_double(), 1.0, 1e-12));
        CHECK(approx_eq(frame[3905].get("c_stress[2]")->as_double(), -67.6015, 1e-3));
        CHECK(approx_eq(frame[3905].get("v_sq_pos")->as_double(), 345.766, 1e-3));
        CHECK(approx_eq(frame[3905].get("i_flag")->as_double(), 0.0, 1e-12));

        CHECK(!frame.get("is_unwrapped").value().as_bool());
    }

    SECTION("Errors") {
        // ITEM: TIMESTEP issues
        auto file = Trajectory("data/lammps/bad/timestep-no-item.lammpstrj");
        CHECK_THROWS_WITH(file.read(), "can not read next step as LAMMPS format: expected an ITEM entry");

        file = Trajectory("data/lammps/bad/timestep-item-name.lammpstrj");
        CHECK_THROWS_WITH(file.read(), "can not read next step as LAMMPS format: expected 'TIMESTEP' got 'DUMMY'");

        // ITEM: BOX BOUNDS issues
        CHECK_THROWS_WITH(
            Trajectory("data/lammps/bad/box-not-item.lammpstrj"),
            "expected 'ITEM: BOX BOUNDS' after the number of atoms in LAMMPS trajectory, got 'DUMMY'"
        );
        CHECK_THROWS_WITH(
            Trajectory("data/lammps/bad/box-item-name.lammpstrj"),
            "expected 'ITEM: BOX BOUNDS' after the number of atoms in LAMMPS trajectory, got 'ITEM: DUMMY'"
        );

        file = Trajectory("data/lammps/bad/box-not-numbers.lammpstrj");
        CHECK(file.size() == 3);
        CHECK_THROWS_WITH(
            file.read(),
            "can not read box header in LAMMPS format: incomplete box dimensions in LAMMPS format, expected 2 but got 1"
        );
        CHECK_THROWS_WITH(
            file.read_at(1),
            "can not read box header in LAMMPS format: incomplete box dimensions in LAMMPS format, expected 2 but got 1"
        );
        // read a step after an exception was thrown
        CHECK_THROWS_WITH(
            file.read(),
            "can not read box header in LAMMPS format: incomplete box dimensions in LAMMPS format, expected 2 but got 1"
        );

        file = Trajectory("data/lammps/bad/box-wrong-size.lammpstrj");
        CHECK(file.size() == 3);
        CHECK_THROWS_WITH(
            file.read(),
            "can not read box header in LAMMPS format: incomplete box dimensions in LAMMPS format, expected 3 but got 2"
        );
        CHECK_THROWS_WITH(
            file.read_at(1),
            "can not read box header in LAMMPS format: incomplete box dimensions in LAMMPS format, expected 3 but got 2"
        );
        // read a step after an exception was thrown
        CHECK_THROWS_WITH(
            file.read(),
            "can not read box header in LAMMPS format: incomplete box dimensions in LAMMPS format, expected 3 but got 2"
        );

        // ITEM: ATOMS issues
        CHECK_THROWS_WITH(
            Trajectory("data/lammps/bad/atom-no-item.lammpstrj"),
            "could not read atom header for LAMMPS trajectory in this line: 'DUMMY'"
        );

        CHECK_THROWS_WITH(
            Trajectory("data/lammps/bad/atom-item-name.lammpstrj"),
            "could not read atom header for LAMMPS trajectory in this line: 'ITEM: DUMMY'"
        );

        file = Trajectory("data/lammps/bad/atom-too-many-fields.lammpstrj");
        CHECK_THROWS_WITH(
            file.read(),
            "LAMMPS atom line has wrong number of fields: expected 5 got 6"
        );

        file = Trajectory("data/lammps/bad/atom-duplicated-id.lammpstrj");
        CHECK_THROWS_WITH(
            file.read(),
            "found atoms with the same ID in LAMMPS format: 2 is already present"
        );

        CHECK_THROWS_WITH(
            Trajectory("data/lammps/bad/items-after-atoms.lammpstrj"),
            "could not find 'ITEM: NUMBER OF ATOMS' in LAMMPS trajectory"
        );
    }
}

// A general triclinic box (dump_modify triclinic/general) with edge vectors A, B, C and origin O.
// Expected values are computed independently in Python from the LAMMPS convention: the box
// corner is O, and a general position P is P_restricted = O + R (P - O), with R the rotation
// built from A, B and C ("Howto triclinic"). Scaled coordinates are measured from O.
static std::string crlf(std::string text) {
    std::string result;
    for (char c : text) {
        if (c == '\n') {
            result += '\r';
        }
        result += c;
    }
    return result;
}

// the general box of the tests: A = (2, 1, 0), B = (0, 3, 1), C = (1, 0, 2.5), O = (1, 2, 3)
static const char* GENERAL_BOX_ROWS = "2 1 0 1\n0 3 1 2\n1 0 2.5 3\n";

// one snapshot: the atoms are the rows of `atoms` after its header line
// `flags` are the boundary flags after "abc origin", as LAMMPS writes them
static std::string general_dump(
    const std::string& header_rows, const std::string& atoms, const std::string& flags = " pp pp pp"
) {
    size_t natoms = 0;
    for (char c : atoms) {
        natoms += (c == '\n') ? 1 : 0;
    }
    natoms -= 1;
    return "ITEM: TIMESTEP\n0\nITEM: NUMBER OF ATOMS\n" + std::to_string(natoms) +
           "\nITEM: BOX BOUNDS abc origin" + flags + "\n" + header_rows + "ITEM: ATOMS " + atoms;
}

TEST_CASE("Read general triclinic boxes") {
    SECTION("Unscaled coordinates and velocities") {
        std::string content = general_dump(GENERAL_BOX_ROWS, R"(id type x y z vx vy vz
1 1 2 3 4 0.1 -0.2 0.3
2 1 3.5 2.5 5 1 0 0.5
)");
        auto file = Trajectory::memory_reader(content.data(), content.size(), "LAMMPS");
        auto frame = file.read();
        CHECK(frame.cell().shape() == UnitCell::TRICLINIC);
        auto matrix = frame.cell().matrix();
        CHECK(approx_eq(matrix[0][0], 2.2360680, 1e-6));
        CHECK(approx_eq(matrix[1][0], 1.3416408, 1e-6));
        CHECK(approx_eq(matrix[1][1], 2.8635642, 1e-6));
        CHECK(approx_eq(matrix[2][0], 0.8944272, 1e-6));
        CHECK(approx_eq(matrix[2][1], 0.4539797, 1e-6));
        CHECK(approx_eq(matrix[2][2], 2.4987802, 1e-6));

        auto positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D(2.3416408, 2.7682733, 3.7808688), 1e-6));
        CHECK(approx_eq(positions[1], Vector3D(3.4596748, 2.0698430, 5.1083458), 1e-6));
        auto velocities = *frame.velocities();
        CHECK(approx_eq(velocities[0], Vector3D(0.0, -0.1047645, 0.3591997), 1e-6));
        CHECK(approx_eq(velocities[1], Vector3D(0.8944272, -0.2444506, 0.6246950), 1e-6));

        auto a = frame.get("lammps_general_a")->as_vector3d();
        auto b = frame.get("lammps_general_b")->as_vector3d();
        auto c = frame.get("lammps_general_c")->as_vector3d();
        auto origin = frame.get("lammps_general_origin")->as_vector3d();
        CHECK(approx_eq(a, Vector3D(2, 1, 0), 1e-12));
        CHECK(approx_eq(b, Vector3D(0, 3, 1), 1e-12));
        CHECK(approx_eq(c, Vector3D(1, 0, 2.5), 1e-12));
        CHECK(approx_eq(origin, Vector3D(1, 2, 3), 1e-12));

        // the rotation of the restricted frame, rebuilt from the stored box: P = O + R^T (P_r - O)
        auto e1 = a * (1.0 / a.norm());
        auto in_plane = b - e1 * dot(b, e1);
        auto e2 = in_plane * (1.0 / in_plane.norm());
        auto e3 = cross(e1, e2);
        auto to_general = [&](const Vector3D& p) {
            auto d = p - origin;
            return origin + e1 * d[0] + e2 * d[1] + e3 * d[2];
        };
        CHECK(approx_eq(to_general(positions[0]), Vector3D(2, 3, 4), 1e-9));
        CHECK(approx_eq(to_general(positions[1]), Vector3D(3.5, 2.5, 5), 1e-9));
        CHECK(approx_eq(velocities[0], Vector3D(0.0, -0.1047645, 0.3591997), 1e-6));
    }

    SECTION("Scaled coordinates, without flags, with CRLF line endings") {
        std::string content = crlf(general_dump(GENERAL_BOX_ROWS, R"(id type xs ys zs
1 1 0.25 0.5 0.75
2 1 0.5 0.25 0.1
)", ""));
        auto file = Trajectory::memory_reader(content.data(), content.size(), "LAMMPS");
        auto frame = file.read();
        auto positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D(2.9006578, 3.7722669, 4.8740851), 1e-6));
        CHECK(approx_eq(positions[1], Vector3D(2.5428869, 2.7612890, 3.2498780), 1e-6));
        CHECK(approx_eq(frame.cell().matrix()[2][2], 2.4987802, 1e-6));
    }

    SECTION("Image flags are applied in the restricted frame") {
        std::string content = general_dump(GENERAL_BOX_ROWS, R"(id type x y z ix iy iz
1 1 2 3 4 1 0 -1
)");
        auto file = Trajectory::memory_reader(content.data(), content.size(), "LAMMPS");
        auto frame = file.read();
        CHECK(approx_eq(frame.positions()[0], Vector3D(3.6832816, 2.3142936, 1.2820886), 1e-6));
    }

    SECTION("Unwrapped coordinates xu and scaled unwrapped xsu") {
        // xu is absolute and general: rotated like x; xsu already counts the image
        // (so the image flags do not add to it)
        std::string unwrapped = general_dump(GENERAL_BOX_ROWS, R"(id type xu yu zu ix iy iz
1 1 2 3 4 1 0 -1
)");
        auto file = Trajectory::memory_reader(unwrapped.data(), unwrapped.size(), "LAMMPS");
        auto frame = file.read();
        CHECK(approx_eq(frame.positions()[0], Vector3D(2.3416408, 2.7682733, 3.7808688), 1e-6));

        std::string scaled = general_dump(GENERAL_BOX_ROWS, R"(id type xsu ysu zsu ix iy iz
1 1 0.25 0.5 0.75 1 0 -1
)");
        auto file_scaled = Trajectory::memory_reader(scaled.data(), scaled.size(), "LAMMPS");
        auto frame_scaled = file_scaled.read();
        CHECK(approx_eq(
            frame_scaled.positions()[0], Vector3D(2.9006578, 3.7722669, 4.8740851), 1e-6
        ));
    }

    SECTION("Complete representations are preferred in the order xu, xsu, x, xs") {
        // each representation holds different values; a dump with them all must read the one
        // that comes first in the order, which is the same as with that representation alone
        auto positions_of = [](const std::string& columns, const std::string& row) {
            std::string content = general_dump(GENERAL_BOX_ROWS, columns + "\n" + row + "\n");
            auto file = Trajectory::memory_reader(content.data(), content.size(), "LAMMPS");
            return file.read().positions()[0];
        };
        const auto* all = "id type x y z xs ys zs xu yu zu xsu ysu zsu";
        const auto* all_values = "1 1 2 3 4 0.25 0.5 0.75 5 6 7 0.1 0.2 0.3";
        auto from_all = positions_of(all, all_values);

        CHECK(approx_eq(from_all, positions_of("id type xu yu zu", "1 1 5 6 7"), 1e-9));

        CHECK(approx_eq(
            positions_of("id type x y z xs ys zs xsu ysu zsu",
                         "1 1 2 3 4 0.25 0.5 0.75 0.1 0.2 0.3"),
            positions_of("id type xsu ysu zsu", "1 1 0.1 0.2 0.3"), 1e-9
        ));
        CHECK(approx_eq(
            positions_of("id type x y z xs ys zs", "1 1 2 3 4 0.25 0.5 0.75"),
            positions_of("id type x y z", "1 1 2 3 4"), 1e-9
        ));
        // the four representations hold different positions, so the checks above are not vacuous
        CHECK(!approx_eq(positions_of("id type x y z", "1 1 2 3 4"),
                         positions_of("id type xu yu zu", "1 1 5 6 7"), 1e-6));
    }

    SECTION("Mixed snapshots: a general and then a restricted box") {
        std::string content = general_dump(GENERAL_BOX_ROWS, R"(id type x y z
1 1 2 3 4
2 1 3.5 2.5 5
)") + R"(ITEM: TIMESTEP
1
ITEM: NUMBER OF ATOMS
2
ITEM: BOX BOUNDS pp pp pp
0 10
0 20
0 30
ITEM: ATOMS id type x y z
1 1 1 2 3
2 1 4 5 6
)";
        auto file = Trajectory::memory_reader(content.data(), content.size(), "LAMMPS");
        CHECK(file.size() == 2);
        auto general = file.read();
        CHECK(general.get("lammps_general_a"));
        CHECK(general.cell().shape() == UnitCell::TRICLINIC);

        // the restricted snapshot is read as it is: no rotation, no stale general box
        auto restricted = file.read();
        CHECK(!restricted.get("lammps_general_a"));
        CHECK(restricted.cell().shape() == UnitCell::ORTHORHOMBIC);
        CHECK(approx_eq(restricted.cell().lengths(), Vector3D(10, 20, 30), 1e-9));
        CHECK(approx_eq(restricted.positions()[0], Vector3D(1, 2, 3), 1e-12));
        CHECK(approx_eq(restricted.positions()[1], Vector3D(4, 5, 6), 1e-12));
    }

    SECTION("Positions and velocities are rotated only when they are complete") {
        // no position columns: there is nothing to rotate, the positions stay as upstream has them
        std::string no_positions = general_dump(GENERAL_BOX_ROWS, "id type\n1 1\n2 1\n");
        auto file = Trajectory::memory_reader(no_positions.data(), no_positions.size(), "LAMMPS");
        auto frame = file.read();
        CHECK(approx_eq(frame.positions()[0], Vector3D(0, 0, 0), 1e-12));
        CHECK(approx_eq(frame.positions()[1], Vector3D(0, 0, 0), 1e-12));

        // a partial velocity or position cannot be rotated
        auto reject = [](const std::string& atoms, const std::string& row, const char* message) {
            std::string content = general_dump(GENERAL_BOX_ROWS, atoms + row);
            auto partial = Trajectory::memory_reader(content.data(), content.size(), "LAMMPS");
            CHECK_THROWS_WITH(partial.read(), message);
        };
        reject("id type x y z vx\n", "1 1 0 0 0 0\n",
               "general triclinic LAMMPS dump has incomplete velocities: vx, vy and vz are all "
               "needed to rotate them");
        reject("id type x y\n", "1 1 0 0\n",
               "general triclinic LAMMPS dump has no complete set of positions: x y z, xu yu zu, "
               "xs ys zs or xsu ysu zsu, each with its three distinct axes");
        // a column repeated in the file is still one axis: `x y x` has no z
        reject("id type x y x\n", "1 1 2 3 4\n",
               "general triclinic LAMMPS dump has no complete set of positions: x y z, xu yu zu, "
               "xs ys zs or xsu ysu zsu, each with its three distinct axes");

        // the representation is one whose three distinct axes are all in the file: the complete
        // x y z is read, not the four scaled columns, which are not complete
        std::string mixed = general_dump(
            GENERAL_BOX_ROWS, "id type x y z xs xs xs xs\n1 1 2 3 4 0.25 0.25 0.25 0.25\n"
        );
        auto mixed_file = Trajectory::memory_reader(mixed.data(), mixed.size(), "LAMMPS");
        CHECK(approx_eq(
            mixed_file.read().positions()[0], Vector3D(2.3416408, 2.7682733, 3.7808688), 1e-6
        ));

        // no representation is complete: a repeated column is not an axis
        std::string incomplete = general_dump(
            GENERAL_BOX_ROWS, "id type x y xs xs xs xs\n1 1 2 3 0.25 0.25 0.25 0.25\n"
        );
        auto incomplete_file =
            Trajectory::memory_reader(incomplete.data(), incomplete.size(), "LAMMPS");
        CHECK_THROWS_WITH(
            incomplete_file.read(),
            "general triclinic LAMMPS dump has no complete set of positions: x y z, xu yu zu, "
            "xs ys zs or xsu ysu zsu, each with its three distinct axes"
        );

        // a repeated velocity column does not hide a complete vx vy vz: the velocity is rotated
        std::string repeated = general_dump(
            GENERAL_BOX_ROWS, "id type x y z vx vy vz vx\n1 1 2 3 4 0.1 -0.2 0.3 0.1\n"
        );
        auto repeated_file = Trajectory::memory_reader(repeated.data(), repeated.size(), "LAMMPS");
        auto repeated_frame = repeated_file.read();
        CHECK(approx_eq(
            repeated_frame.velocities()->at(0), Vector3D(0.0, -0.1047645, 0.3591997), 1e-6
        ));
    }

    SECTION("Non-finite values of the box are rejected") {
        // 2e308 overflows a double, and is read as infinity
        std::string origin = general_dump("2 1 0 1\n0 3 1 2\n1 0 2.5 2e308\n",
                                          "id type x y z\n1 1 0 0 0\n");
        auto origin_file = Trajectory::memory_reader(origin.data(), origin.size(), "LAMMPS");
        CHECK_THROWS_WITH(
            origin_file.read(),
            "can not read box header in LAMMPS format: general triclinic box has a "
            "non-finite origin"
        );

        std::string edge = general_dump("2e308 1 0 1\n0 3 1 2\n1 0 2.5 3\n",
                                        "id type x y z\n1 1 0 0 0\n");
        auto edge_file = Trajectory::memory_reader(edge.data(), edge.size(), "LAMMPS");
        CHECK_THROWS_WITH(
            edge_file.read(),
            "can not read box header in LAMMPS format: general triclinic box has "
            "non-finite edge vectors"
        );
    }

    SECTION("Tiny edges are not reported as parallel, and small volumes are accepted") {
        // edges of 1e-170: the squares of their components underflow to zero, so a length taken
        // from the raw edge would be zero and the edges would look parallel. The reader normalizes
        // them first and accepts the box; UnitCell then reads a cell this small as infinite, and
        // its matrix as zero
        std::string tiny = general_dump("1e-170 0 0 0\n0 1e-170 0 0\n0 0 1e-170 0\n",
                                        "id type x y z\n1 1 0 0 0\n");
        auto tiny_file = Trajectory::memory_reader(tiny.data(), tiny.size(), "LAMMPS");
        auto tiny_frame = tiny_file.read();
        CHECK(tiny_frame.cell().shape() == UnitCell::INFINITE);
        CHECK(tiny_frame.cell().matrix()[0][0] == 0.0);

        // the normalized volume is the z component of the unit C: 1.1e-12 is accepted, 0.9e-12
        // is rejected as coplanar, on either side of the 1e-12 cutoff
        std::string above = general_dump("1 0 0 0\n0 1 0 0\n1 0 1.1e-12 0\n",
                                         "id type x y z\n1 1 0 0 0\n");
        auto above_file = Trajectory::memory_reader(above.data(), above.size(), "LAMMPS");
        CHECK_NOTHROW(above_file.read());

        std::string below = general_dump("1 0 0 0\n0 1 0 0\n1 0 0.9e-12 0\n",
                                         "id type x y z\n1 1 0 0 0\n");
        auto below_file = Trajectory::memory_reader(below.data(), below.size(), "LAMMPS");
        CHECK_THROWS_WITH(
            below_file.read(),
            "can not read box header in LAMMPS format: general triclinic box edge vectors are "
            "coplanar"
        );

        // the sines of two angles are 5e-5: the volume is 2.5e-9, which LAMMPS accepts
        std::string small_volume = general_dump("1 0 0 0\n1 5e-5 0 0\n1 0 5e-5 0\n",
                                                "id type x y z\n1 1 0 0 0\n");
        auto small_file =
            Trajectory::memory_reader(small_volume.data(), small_volume.size(), "LAMMPS");
        CHECK(small_file.read().cell().shape() == UnitCell::TRICLINIC);
    }

    SECTION("Degenerate and left-handed boxes are rejected") {
        const auto* prefix = "can not read box header in LAMMPS format: ";
        auto reject = [&](const char* rows, const char* message) {
            std::string content = general_dump(rows, "id type x y z\n1 1 0 0 0\n");
            auto file = Trajectory::memory_reader(content.data(), content.size(), "LAMMPS");
            CHECK_THROWS_WITH(file.read(), std::string(prefix) + message);
        };
        // rows need four values: the edge vector and one component of the origin
        reject(
            "1 0 0\n0 1 0\n0 0 1\n",
            "incomplete box dimensions in LAMMPS format, expected 4 but got 3"
        );
        // values must be finite
        std::string non_finite =
            general_dump("nan 0 0 0\n0 3 1 2\n1 0 2.5 3\n", "id type x y z\n1 1 0 0 0\n");
        auto nan_file = Trajectory::memory_reader(non_finite.data(), non_finite.size(), "LAMMPS");
        CHECK_THROWS_AS(nan_file.read(), FormatError);

        // runs of spaces and tabs separate the names and values of the header and rows
        std::string tabs =
            "ITEM: TIMESTEP\n0\nITEM: NUMBER OF ATOMS\n1\n"
            "ITEM: BOX BOUNDS abc\torigin  pp\tpp pp\n"
            "2\t1 0 1\n0 \t3 1 2\n1 0 2.5\t3\nITEM: ATOMS id type x y z\n1 1 0 0 0\n";
        auto tab_file = Trajectory::memory_reader(tabs.data(), tabs.size(), "LAMMPS");
        auto tab_frame = tab_file.read();
        CHECK(approx_eq(tab_frame.cell().matrix()[1][1], 2.8635642, 1e-6));

        // the BOX BOUNDS prefix is followed by a space, as in every box header
        std::string tab_prefix =
            "ITEM: TIMESTEP\n0\nITEM: NUMBER OF ATOMS\n1\n"
            "ITEM: BOX\tBOUNDS abc origin pp pp pp\n"
            "2 1 0 1\n0 3 1 2\n1 0 2.5 3\nITEM: ATOMS id type x y z\n1 1 0 0 0\n";
        CHECK_THROWS_AS(
            Trajectory::memory_reader(tab_prefix.data(), tab_prefix.size(), "LAMMPS").read(),
            FormatError
        );

        // zero-length edge vector
        reject(
            "0 0 0 0\n0 3 1 2\n1 0 2.5 3\n",
            "general triclinic box has a zero-length edge vector"
        );
        // A and B parallel
        reject(
            "1 0 0 0\n2 0 0 0\n0 0 1 0\n",
            "general triclinic box edge vectors A and B are parallel"
        );
        // A and B nearly parallel: 1 + 2^-52 in B, sin(A, B) ~ 1e-16
        reject("1 1 0 0\n1.0000000000000002 1 0 0\n0 0 1 0\n",
               "general triclinic box edge vectors A and B are parallel");
        // A, B and C in a plane
        reject("1 0 0 0\n0 1 0 0\n1 1 0 0\n", "general triclinic box edge vectors are coplanar");
        // A x B points along -C
        reject("1 0 0 0\n0 1 0 0\n0 0 -1 0\n", "general triclinic box must be right-handed");
    }
}

TEST_CASE("Write files in LAMMPS Atom format") {
    SECTION("Single frame") {
        auto tmpfile = NamedTempPath(".lammpstrj");
        const auto* EXPECTED_CONTENT = "ITEM: UNITS\n"
                                      "real\n"
                                      "ITEM: TIMESTEP\n"
                                      "0\n"
                                      "ITEM: NUMBER OF ATOMS\n"
                                      "2\n"
                                      "ITEM: BOX BOUNDS pp pp pp\n"
                                      "0.000000000000e+00 0.000000000000e+00\n"
                                      "0.000000000000e+00 0.000000000000e+00\n"
                                      "0.000000000000e+00 0.000000000000e+00\n"
                                      "ITEM: ATOMS id xu yu zu type element mass q\n"
                                      "1 1 2 3 1 A 0 0\n"
                                      "2 1 2 3 2 B 10.81 0\n";

        auto frame = Frame(UnitCell());
        frame.add_atom(Atom("A"), {1, 2, 3});
        frame.add_atom(Atom("B"), {1, 2, 3});
        auto file = Trajectory(tmpfile, 'w');
        file.write(frame);
        file.close();

        auto check_traj = Trajectory(tmpfile);
        CHECK(check_traj.size() == 1);
        frame = check_traj.read();
        CHECK(frame.size() == 2);
        CHECK(approx_eq(frame.positions()[1], Vector3D(1.0, 2.0, 3.0), 1e-3));
        CHECK(frame[0].type() == "1"); // generated type should start at 1
        CHECK(frame[1].type() == "2");
        CHECK(frame.cell().shape() == UnitCell::INFINITE);
        check_traj.close();

        auto content = read_text_file(tmpfile);
        CHECK(content == EXPECTED_CONTENT);
    }

    SECTION("Multiple frames") {
        auto tmpfile = NamedTempPath(".lammpstrj");
        const auto* EXPECTED_CONTENT =
            "ITEM: UNITS\n"
            "real\n"
            "ITEM: TIMESTEP\n"
            "0\n"
            "ITEM: NUMBER OF ATOMS\n"
            "4\n"
            "ITEM: BOX BOUNDS pp pp pp\n"
            "0.000000000000e+00 2.200000000000e+01\n"
            "0.000000000000e+00 2.200000000000e+01\n"
            "0.000000000000e+00 2.200000000000e+01\n"
            "ITEM: ATOMS id xu yu zu type element mass q\n"
            "1 1 2 3 1 A 0 0\n"
            "2 1 2 3 2 B 10.81 0\n"
            "3 1 2 3 10 C 12.011 0\n"
            "4 1 2 3 11 D 0 0\n"
            "ITEM: UNITS\n"
            "cgs\n"
            "ITEM: TIME\n"
            "235.67\n"
            "ITEM: TIMESTEP\n"
            "0\n"
            "ITEM: NUMBER OF ATOMS\n"
            "7\n"
            "ITEM: BOX BOUNDS xy xz yz pp pp pp\n"
            "0.000000000000e+00 2.200000000000e+01 -1.100000000000e+01\n"
            "0.000000000000e+00 1.905255888326e+01 -2.200000000000e+01\n"
            "0.000000000000e+00 3.020991811064e+01 2.322414363865e+01\n"
            "ITEM: ATOMS id xu yu zu type element mass q vx vy vz\n"
            "1 1 2 3 1 A 0 -1 0 0 0\n"
            "2 1 2 3 2 B 10.81 2.5 0 0 0\n"
            "3 1 2 3 12 C 12.011 0 0 0 0\n"
            "4 1 2 3 11 D 0 0 0 0 0\n"
            "5 4 5 6 13 E 0 0 9 10 11\n"
            "6 4 5 6 14 F 18.9984 0 9 10 11\n"
            "7 4 5 6 15 G 0 0 9 10 11\n";

        auto frame = Frame(UnitCell({22, 22, 22}));
        frame.add_atom(Atom("A"), {1, 2, 3});
        frame.add_atom(Atom("B"), {1, 2, 3});
        frame.add_atom(Atom("C"), {1, 2, 3});
        frame.add_atom(Atom("D"), {1, 2, 3});
        // set the first types to valid LAMMPS types
        frame[0].set_type("1");
        frame[1].set_type("2");
        frame[2].set_type("10");

        auto file = Trajectory(tmpfile, 'w');
        file.write(frame);

        frame[2].set_type(""); // empty type

        frame.set("lammps_units", "cgs");
        frame.set("time", 235.67);
        frame.set_cell(UnitCell({22, 22, 44}, {45, 120, 120}));
        frame.add_velocities();

        frame.add_atom(Atom("E"), {4, 5, 6}, {9, 10, 11});
        frame.add_atom(Atom("F"), {4, 5, 6}, {9, 10, 11});
        frame.add_atom(Atom("G"), {4, 5, 6}, {9, 10, 11});

        frame[0].set_charge(-1.0);
        frame[1].set_charge(2.5);

        file.write(frame);
        file.close();

        auto check_traj = Trajectory(tmpfile);
        CHECK(check_traj.size() == 2);
        CHECK(check_traj.read().size() == 4);
        frame = check_traj.read();
        CHECK(frame.size() == 7);
        CHECK(approx_eq(frame.positions()[0], Vector3D(1.0, 2.0, 3.0), 1e-3));
        CHECK(frame.cell().shape() == UnitCell::TRICLINIC);
        CHECK(approx_eq(frame.cell().lengths(), Vector3D(22.0, 22.0, 44.0), 1e-2));
        CHECK(approx_eq(frame.cell().angles(), Vector3D(45.0, 120.0, 120.0), 1e-2));
        check_traj.close();

        auto content = read_text_file(tmpfile);
        CHECK(content == EXPECTED_CONTENT);
    }
}

TEST_CASE("Read files in memory") {
    SECTION("Reading from memory") {
        std::string content(R"(ITEM: TIMESTEP
0
ITEM: NUMBER OF ATOMS
2
ITEM: BOX BOUNDS pp pp pp
0.0000000000000000e+00 2.0000000000000000e+01
0.0000000000000000e+00 3.0000000000000000e+01
0.0000000000000000e+00 4.0000000000000000e+01
ITEM: ATOMS id type x y z
1 1 5 5 5
2 5 6.5 6.5 6.5
)");

        auto file = Trajectory::memory_reader(content.data(), content.size(), "LAMMPS");
        CHECK(file.size() == 1);

        auto frame = file.read();
        CHECK(frame.size() == 2);
        CHECK(frame.cell().shape() == UnitCell::ORTHORHOMBIC);
        CHECK(approx_eq(frame.cell().lengths(), Vector3D(20.0, 30.0, 40.0), 1e-2));
        CHECK(approx_eq(frame.cell().angles(), Vector3D(90.0, 90.0, 90.0), 1e-2));
        auto positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D(5.0, 5.0, 5.0), 1e-2));
        CHECK(approx_eq(positions[1], Vector3D(6.5, 6.5, 6.5), 1e-2));
        CHECK(frame[0].type() == "1");
        CHECK(frame[0].name() == "");
        CHECK(frame[1].type() == "5");
    }

    SECTION("Frame properties") {
        std::string content(R"(ITEM: UNITS
lj
ITEM: TIME
250.5
ITEM: TIMESTEP
5
ITEM: NUMBER OF ATOMS
0
ITEM: BOX BOUNDS pp pp pp
0.0000000000000000e+00 1.0000000000000000e+01
0.0000000000000000e+00 1.0000000000000000e+01
0.0000000000000000e+00 1.0000000000000000e+01
ITEM: ATOMS id type x y z
ITEM: UNITS
metal
ITEM: TIMESTEP
15
ITEM: NUMBER OF ATOMS
3
ITEM: BOX BOUNDS pp pp pp
0.0000000000000000e+00 1.0000000000000000e+01
0.0000000000000000e+00 1.0000000000000000e+01
0.0000000000000000e+00 1.0000000000000000e+01
ITEM: ATOMS id type x y z
1 1 5 5 5
2 1 5 5 5
3 1 5 5 5
ITEM: TIME
335.678
ITEM: TIMESTEP
20
ITEM: NUMBER OF ATOMS
0
ITEM: BOX BOUNDS pp pp pp
0.0000000000000000e+00 1.0000000000000000e+01
0.0000000000000000e+00 1.0000000000000000e+01
0.0000000000000000e+00 1.0000000000000000e+01
ITEM: ATOMS id type x y z
)");

        auto file = Trajectory::memory_reader(content.data(), content.size(), "LAMMPS");
        CHECK(file.size() == 3);

        auto frame = file.read();
        CHECK(frame.size() == 0);
        CHECK(*frame.get("lammps_units") == "lj");
        CHECK(approx_eq((*frame.get("time")).as_double(), 250.5, 1e-6));
        CHECK(frame.index() == 0);
        CHECK(frame.get("simulation_step")->as_double() == 5);

        frame = file.read();
        CHECK(frame.size() == 3);
        CHECK(*frame.get("lammps_units") == "metal");
        CHECK(!frame.get("time"));
        CHECK(frame.index() == 1);
        CHECK(frame.get("simulation_step")->as_double() == 15);

        frame = file.read();
        CHECK(frame.size() == 0);
        CHECK(!frame.get("lammps_units"));
        CHECK(approx_eq((*frame.get("time")).as_double(), 335.678, 1e-6));
        CHECK(frame.index() == 2);
        CHECK(frame.get("simulation_step")->as_double() == 20);
    }

    SECTION("Atom properties") {
        std::string content(R"(ITEM: TIMESTEP
7
ITEM: NUMBER OF ATOMS
2
ITEM: BOX BOUNDS pp pp pp
-1.5000000000000000e+00 2.0000000000000000e+01
-2.6000000000000000e+00 3.0000000000000000e+01
-3.7000000000000000e+00 4.0000000000000000e+01
ITEM: ATOMS type element z mass y x vy vz q id
32 Ge -1.234 72.6 50.432 1.555 -2.345 6.456 2.5 2
87 Fr 7 223.0 6 5 8 9 -1 1
)"); // column order very messed up

        auto file = Trajectory::memory_reader(content.data(), content.size(), "LAMMPS");
        CHECK(file.size() == 1);

        auto frame = file.read();
        CHECK(frame.size() == 2);
        CHECK(approx_eq(frame.cell().lengths(), Vector3D(21.5, 32.6, 43.7), 1e-2));
        CHECK(approx_eq(frame.cell().angles(), Vector3D(90.0, 90.0, 90.0), 1e-2));
        auto positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D(5.0, 6.0, 7.0), 1e-2));
        CHECK(approx_eq(positions[1], Vector3D(1.555, 50.432, -1.234), 1e-2));
        auto velocities = *frame.velocities();
        CHECK(approx_eq(velocities[0], Vector3D(0.0, 8.0, 9.0), 1e-6));
        CHECK(approx_eq(velocities[1], Vector3D(0.0, -2.345, 6.456), 1e-6));
        CHECK(frame.index() == 0);
        CHECK(frame.get("simulation_step")->as_double() == 7);
        CHECK(frame[0].type() == "87");
        CHECK(frame[1].type() == "32");
        CHECK(frame[0].name() == "Fr");
        CHECK(frame[1].name() == "Ge");
        CHECK(approx_eq(frame[0].mass(), 223.0, 1e-6));
        CHECK(approx_eq(frame[1].mass(), 72.6, 1e-6));
        CHECK(approx_eq(frame[0].charge(), -1, 1e-6));
        CHECK(approx_eq(frame[1].charge(), 2.5, 1e-6));
    }

    SECTION("Best position representation") {
        std::string content(R"(ITEM: TIMESTEP
0
ITEM: NUMBER OF ATOMS
1
ITEM: BOX BOUNDS pp pp pp
0.0000000000000000e+00 2.0000000000000000e+01
0.0000000000000000e+00 3.0000000000000000e+01
0.0000000000000000e+00 4.0000000000000000e+01
ITEM: ATOMS id type y z xs ys zs
1 1 -1 -1 0.5 0.5 0.5
ITEM: TIMESTEP
1
ITEM: NUMBER OF ATOMS
1
ITEM: BOX BOUNDS pp pp pp
0.0000000000000000e+00 2.0000000000000000e+01
0.0000000000000000e+00 3.0000000000000000e+01
0.0000000000000000e+00 4.0000000000000000e+01
ITEM: ATOMS id type x y z xu yu zu xus yus zus
1 1 -1 -1 -1 150.5 160.6 170.7 -1 -1 -1
ITEM: TIMESTEP
2
ITEM: NUMBER OF ATOMS
1
ITEM: BOX BOUNDS pp pp pp
0.0000000000000000e+00 2.0000000000000000e+01
0.0000000000000000e+00 3.0000000000000000e+01
0.0000000000000000e+00 4.0000000000000000e+01
ITEM: ATOMS id type
1 1
)");

        auto file = Trajectory::memory_reader(content.data(), content.size(), "LAMMPS");
        CHECK(file.size() == 3);

        auto frame = file.read();
        CHECK(frame.size() == 1);
        auto positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D(10.0, 15.0, 20.0), 1e-2));

        frame = file.read();
        CHECK(frame.size() == 1);
        positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D(150.5, 160.6, 170.7), 1e-2));

        frame = file.read();
        CHECK(frame.size() == 1);
        positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D(0.0, 0.0, 0.0), 1e-2));
    }

    SECTION("Triclinic boxes") {
        std::string content(R"(ITEM: TIMESTEP
0
ITEM: NUMBER OF ATOMS
1
ITEM: BOX BOUNDS pp pp pp xy xz yz
-4.0000000000000000e+00 6.0000000000000000e+00 5.0000000000000000e+00
0.0000000000000000e+00 2.0000000000000000e+01 4.0000000000000000e+00
-1.0000000000000000e+00 1.0000000000000000e+01 3.5000000000000000e+00
ITEM: ATOMS id type x y z
1 1 5 5 5
ITEM: TIMESTEP
1
ITEM: NUMBER OF ATOMS
1
ITEM: BOX BOUNDS xy xz yz pp pp pp
-4.0000000000000000e+00 6.0000000000000000e+00 5.0000000000000000e+00
0.0000000000000000e+00 2.0000000000000000e+01 4.0000000000000000e+00
-1.0000000000000000e+00 1.0000000000000000e+01 3.5000000000000000e+00
ITEM: ATOMS id type xs ys zs ix iy iz
1 1 0.604545 0.154545 0.545455 3 1 1
)"); // in older LAMMPS versions (pre Apr 2011 [f7ce527]) the boundary flags come before 'xy xz yz'

        auto file = Trajectory::memory_reader(content.data(), content.size(), "LAMMPS");
        CHECK(file.size() == 2);

        auto frame = file.read();
        CHECK(frame.size() == 1);
        CHECK(frame.cell().shape() == UnitCell::TRICLINIC);
        CHECK(approx_eq(frame.cell().lengths(), Vector3D(10.0, 20.616, 12.217), 1e-3));
        CHECK(approx_eq(frame.cell().angles(), Vector3D(69.063, 70.888, 75.964), 1e-3));
        auto positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D(5.0, 5.0, 5.0), 1e-2));

        frame = file.read();
        CHECK(frame.size() == 1);
        CHECK(frame.cell().shape() == UnitCell::TRICLINIC);
        CHECK(approx_eq(frame.cell().lengths(), Vector3D(10.0, 20.616, 12.217), 1e-3));
        CHECK(approx_eq(frame.cell().angles(), Vector3D(69.063, 70.888, 75.964), 1e-3));
        positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D(44.0, 28.5, 16.0), 1e-3));
    }
}
