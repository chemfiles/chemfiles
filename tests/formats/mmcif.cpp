// Chemfiles, a modern library for chemistry file reading and writing
// Copyright (C) Guillaume Fraux and contributors -- BSD license
#include "catch.hpp"
#include "helpers.hpp"
#include "chemfiles.hpp"
using namespace chemfiles;

TEST_CASE("Read files in mmCIF format") {
    SECTION("Read single step") {
        auto file = Trajectory("data/cif/4hhb.cif");
        Frame frame = file.read();

        // If comparing to the RCSB-PDB file,
        // remember that TER increases the number of atoms
        CHECK(frame.size() == 4779);

        // Check reading positions
        auto positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D(6.204, 16.869, 4.854), 1e-3));
        CHECK(approx_eq(positions[296], Vector3D(10.167, -7.889, -16.138 ), 1e-3));
        CHECK(approx_eq(positions[4778], Vector3D(-1.263, -2.837, -21.251 ), 1e-3));

        // Check the unit cell
        CHECK(frame.cell().shape() == UnitCell::TRICLINIC);
        CHECK(approx_eq(frame.cell().lengths(), {63.150, 83.590, 53.800}, 1e-3));
        CHECK(approx_eq(frame.cell().angles(), {90.00, 99.34, 90.00}, 1e-3));

        // Check residue information
        // Note: CIF files are silly and treat all waters as one Residue....
        CHECK(frame.topology().residues().size() == 584);

        // Iron in Heme
        auto residue = *frame.topology().residue_for_atom(4557);
        CHECK(residue.size() == 43);
        CHECK(residue.name() == "HEM");
        CHECK(residue.get("is_standard_pdb")->as_bool() == false);

        // Check residue connectivity
        const auto& topology = frame.topology();
        auto residue1 = *frame.topology().residue_for_atom(0);
        // First two atoms are in the same residue
        CHECK(residue1 == *frame.topology().residue_for_atom(1));

        auto residue2 = *frame.topology().residue_for_atom(8);
        CHECK(topology.are_linked(residue1, residue2));

        auto residue3 = *frame.topology().residue_for_atom(17);
        CHECK(!topology.are_linked(residue1, residue3));
        CHECK(topology.are_linked(residue2, residue3));

        // Chain information
        CHECK(residue.get("chainid"));
        CHECK(residue.get("chainname"));

        CHECK(residue.get("chainid")->as_string() == "J");
        CHECK(residue.get("chainname")->as_string() == "D");

        CHECK(residue.contains(4525));

        // All waters for an entry are in the same residues
        auto water_res = *frame.topology().residue_for_atom(4558);
        CHECK(water_res.size() == 56);
        CHECK(water_res.name() == "HOH");

        CHECK(water_res.get("chainid"));
        CHECK(water_res.get("chainname"));

        CHECK(water_res.get("chainid")->as_string() == "K");
        CHECK(water_res.get("chainname")->as_string() == "A");

        // All waters for an entry are in the same residue, so this is
        // a different entity.
        auto water_res2 = *frame.topology().residue_for_atom(4614);
        CHECK(water_res2.size() == 57);
        CHECK(water_res2.name() == "HOH");

        CHECK(water_res2.get("chainid"));
        CHECK(water_res2.get("chainname"));

        CHECK(water_res2.get("chainid")->as_string() == "L");
        CHECK(water_res2.get("chainname")->as_string() == "B");
    }

    SECTION("Check nsteps") {
        auto file = Trajectory("data/cif/1j8k.cif");
        CHECK(file.size() == 20);
    }

    SECTION("Read next step") {
        auto file = Trajectory("data/cif/1j8k.cif");
        auto frame = file.read();
        CHECK(frame.size() == 1402);

        frame = file.read();
        CHECK(frame.size() == 1402);
        auto positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D(-9.134, 11.149, 6.990), 1e-3));
        CHECK(approx_eq(positions[1401], Vector3D(4.437, -13.250, -22.569), 1e-3));
    }

    SECTION("Read a specific step") {
        auto file = Trajectory("data/cif/1j8k.cif");

        auto frame = file.read_at(13);
        CHECK(frame.size() == 1402);
        auto positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D(-5.106, 16.212, 4.562), 1e-3));
        CHECK(approx_eq(positions[1401], Vector3D(5.601, -22.571, -16.631), 1e-3));
        CHECK(frame.topology().residue(0).get("is_standard_pdb")->as_bool());

        // Rewind
        frame = file.read_at(1);
        CHECK(frame.size() == 1402);
        positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D( -9.134, 11.149, 6.990), 1e-3));
        CHECK(approx_eq(positions[1401], Vector3D(4.437, -13.250, -22.569), 1e-3));
    }

    SECTION("Read the entire file") {
        auto file = Trajectory("data/cif/1j8k.cif");
        auto frame = file.read();

        CHECK(frame.get("name")->as_string() ==
              "NMR STRUCTURE OF THE FIBRONECTIN EDA DOMAIN, NMR, 20 STRUCTURES");
        CHECK(frame.get("pdb_idcode")->as_string() == "1J8K");

        size_t count = 1;
        while (!file.done()) {
            frame = file.read();
            ++count;
        }

        CHECK(count == file.size());
        CHECK(frame.size() == 1402);
    }

    SECTION("1AKE") {
        auto file = Trajectory("data/cif/1ake.cif.gz");
        REQUIRE(file.size() == 1);

        auto frame = file.read();
        CHECK(frame.size() == 3816);
    }
}

TEST_CASE("Write mmCIF file") {
    auto tmpfile = NamedTempPath(".mmcif");
    const auto* EXPECTED_CONTENT =
    "# generated by Chemfiles\n"
    "#\n"
    "_cell.length_a 22.0000\n"
    "_cell.length_b 22.0000\n"
    "_cell.length_c 22.0000\n"
    "_cell.length_alpha 90.0000\n"
    "_cell.length_beta  90.0000\n"
    "_cell.length_gamma 90.0000\n"
    "#\n"
    "loop_\n"
    "_atom_site.group_PDB\n"
    "_atom_site.id\n"
    "_atom_site.type_symbol\n"
    "_atom_site.label_atom_id\n"
    "_atom_site.label_alt_id\n"
    "_atom_site.label_comp_id\n"
    "_atom_site.label_asym_id\n"
    "_atom_site.label_seq_id\n"
    "_atom_site.Cartn_x\n"
    "_atom_site.Cartn_y\n"
    "_atom_site.Cartn_z\n"
    "_atom_site.pdbx_formal_charge\n"
    "_atom_site.auth_asym_id\n"
    "_atom_site.pdbx_PDB_model_num\n"
    "HETATM 1     A  A    .   . .    .    1.000    2.000    3.000    0.000 . 1\n"
    "ATOM   2     B  B    . foo ?    2    1.000    2.000    3.000    0.000 . 1\n"
    "ATOM   3     C  C    . foo ?    2    1.000    2.000    3.000    0.000 . 1\n"
    "HETATM 4     D  D    . bar G    ?    1.000    2.000    3.000    0.000 A 1\n"
    "HETATM 5     A  A    .   . .    .    4.000    5.000    6.000    0.000 . 2\n"
    "ATOM   6     B  B    . foo ?    2    1.000    2.000    3.000    0.000 . 2\n"
    "ATOM   7     C  C    . foo ?    2    1.000    2.000    3.000    0.000 . 2\n"
    "HETATM 8     D  D    . bar G    ?    1.000    2.000    3.000    0.000 A 2\n";


    auto frame = Frame(UnitCell({22, 22, 22}));
    frame.add_atom(Atom("A"), {1, 2, 3});
    frame.add_atom(Atom("B"), {1, 2, 3});
    frame.add_atom(Atom("C"), {1, 2, 3});
    frame.add_atom(Atom("D"), {1, 2, 3});

    auto res = Residue("foo",2);
    res.add_atom(1);
    res.add_atom(2);
    res.set("is_standard_pdb", true);
    frame.add_residue(std::move(res));

    res = Residue("bar");
    res.set("chainname", "A");
    res.set("chainid", "G");
    res.add_atom(3);
    frame.add_residue(std::move(res));

    auto file = Trajectory(tmpfile, 'w');
    file.write(frame);

    frame.positions()[0] = {4.0, 5.0, 6.0};
    file.write(frame);
    file.close();

    auto content = read_text_file(tmpfile);
    CHECK(EXPECTED_CONTENT == content);
}

TEST_CASE("Read and write files in memory") {
    SECTION("Reading from memory") {
        auto content = read_text_file("data/cif/1j8k.cif");
        auto file = Trajectory::memory_reader(content.data(), content.size(), "mmCIF");

        auto frame = file.read_at(13);
        CHECK(frame.size() == 1402);
        auto positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D(-5.106, 16.212, 4.562), 1e-3));
        CHECK(approx_eq(positions[1401], Vector3D(5.601, -22.571, -16.631), 1e-3));
        CHECK(frame.topology().residue(0).get("is_standard_pdb")->as_bool());

        // Rewind
        frame = file.read_at(1);
        CHECK(frame.size() == 1402);
        positions = frame.positions();
        CHECK(approx_eq(positions[0], Vector3D( -9.134, 11.149, 6.990), 1e-3));
        CHECK(approx_eq(positions[1401], Vector3D(4.437, -13.250, -22.569), 1e-3));
    }
}

TEST_CASE("Errors in mmCIF format") {
    SECTION("Truncated header tags") {
        // Exact 14-byte reproducer for issue 536 and all sibling tag-value pairs
        const char* truncated_tags[] = {
            "_cell_length_a",
            "_cell.length_a",
            "_cell_length_b",
            "_cell.length_b",
            "_cell_length_c",
            "_cell.length_c",
            "_cell_angle_alpha",
            "_cell.angle_alpha",
            "_cell_angle_beta",
            "_cell.angle_beta",
            "_cell_angle_gamma",
            "_cell.angle_gamma",
            "_entry.id",
        };

        for (const char* tag : truncated_tags) {
            std::string content(tag);
            CHECK_THROWS_AS(
                Trajectory::memory_reader(content.data(), content.size(), "mmCIF"),
                FormatError
            );
        }

        // Trailing and leading spaces around a value-less tag
        std::string padded = "  _cell.length_b   \n";
        CHECK_THROWS_WITH(
            Trajectory::memory_reader(padded.data(), padded.size(), "mmCIF"),
            "missing value for '_cell.length_b' in '<in memory>'"
        );

        // Truncated cell tag before a valid _atom_site loop must still fail
        std::string with_atoms =
            "_cell.length_a 10.0\n"
            "_cell.length_b\n"
            "_cell.length_c 10.0\n"
            "loop_\n"
            "_atom_site.type_symbol\n"
            "_atom_site.label_atom_id\n"
            "_atom_site.Cartn_x\n"
            "_atom_site.Cartn_y\n"
            "_atom_site.Cartn_z\n"
            "C CA 1.0 2.0 3.0\n";
        CHECK_THROWS_WITH(
            Trajectory::memory_reader(with_atoms.data(), with_atoms.size(), "mmCIF"),
            "missing value for '_cell.length_b' in '<in memory>'"
        );

        // A _cell tag inside a loop_ header is a column name, not a value-less pair
        std::string looped_cell =
            "loop_\n"
            "_cell.length_a\n"
            "_cell.length_b\n"
            "10.0 20.0\n"
            "#\n"
            "loop_\n"
            "_atom_site.type_symbol\n"
            "_atom_site.label_atom_id\n"
            "_atom_site.Cartn_x\n"
            "_atom_site.Cartn_y\n"
            "_atom_site.Cartn_z\n"
            "C CA 1.0 2.0 3.0\n";
        auto file = Trajectory::memory_reader(looped_cell.data(), looped_cell.size(), "mmCIF");
        auto frame = file.read();
        CHECK(frame.size() == 1);
        CHECK(frame[0].name() == "CA");
    }

    SECTION("Whitespace-only lines") {
        std::string spaces_only = "   \n";
        CHECK_THROWS_WITH(
            Trajectory::memory_reader(spaces_only.data(), spaces_only.size(), "mmCIF"),
            "could not find _atom_site loop in '<in memory>'"
        );

        std::string with_blank_lines =
            "   \n"
            "_entry.id TEST\n"
            "   \n"
            "loop_\n"
            "_atom_site.type_symbol\n"
            "_atom_site.label_atom_id\n"
            "_atom_site.Cartn_x\n"
            "_atom_site.Cartn_y\n"
            "_atom_site.Cartn_z\n"
            "C CA 1.0 2.0 3.0\n"
            "   \n";
        auto file = Trajectory::memory_reader(
            with_blank_lines.data(), with_blank_lines.size(), "mmCIF"
        );
        auto frame = file.read();
        REQUIRE(frame.size() == 1);
        CHECK(frame[0].type() == "C");
        CHECK(frame.get("pdb_idcode")->as_string() == "TEST");
    }

    SECTION("Short _atom_site and _struct.title lines") {
        std::string short_atom_site =
            "loop_\n"
            "_atom_site.type_symbol\n"
            "_atom_site\n";
        CHECK_THROWS_AS(
            Trajectory::memory_reader(short_atom_site.data(), short_atom_site.size(), "mmCIF"),
            FormatError
        );

        std::string title_cases =
            "  _struct.title 'SAMPLE TITLE'\n"
            "loop_\n"
            "_atom_site.type_symbol\n"
            "_atom_site.label_atom_id\n"
            "_atom_site.Cartn_x\n"
            "_atom_site.Cartn_y\n"
            "_atom_site.Cartn_z\n"
            "C CA 1.0 2.0 3.0\n";
        auto file = Trajectory::memory_reader(title_cases.data(), title_cases.size(), "mmCIF");
        auto frame = file.read();
        REQUIRE(frame.size() == 1);
        REQUIRE(frame.get("name"));
        CHECK(frame.get("name")->as_string() == "SAMPLE TITLE");

        std::string empty_title =
            "_struct.title\n"
            "loop_\n"
            "_atom_site.type_symbol\n"
            "_atom_site.label_atom_id\n"
            "_atom_site.Cartn_x\n"
            "_atom_site.Cartn_y\n"
            "_atom_site.Cartn_z\n"
            "C CA 1.0 2.0 3.0\n";
        auto file2 = Trajectory::memory_reader(empty_title.data(), empty_title.size(), "mmCIF");
        auto frame2 = file2.read();
        CHECK(frame2.size() == 1);
        CHECK_FALSE(frame2.get("name"));
    }

    SECTION("Missing or duplicate _atom_site columns") {
        std::string missing_label =
            "loop_\n"
            "_atom_site.type_symbol\n"
            "_atom_site.Cartn_x\n"
            "_atom_site.Cartn_y\n"
            "_atom_site.Cartn_z\n"
            "C 1.0 2.0 3.0\n";
        CHECK_THROWS_WITH(
            Trajectory::memory_reader(missing_label.data(), missing_label.size(), "mmCIF"),
            "could not find _atom_site.label_atom_id or _atom_site.label in '<in memory>'"
        );

        std::string missing_y =
            "loop_\n"
            "_atom_site.type_symbol\n"
            "_atom_site.label_atom_id\n"
            "_atom_site.Cartn_x\n"
            "_atom_site.Cartn_z\n"
            "C CA 1.0 3.0\n";
        CHECK_THROWS_WITH(
            Trajectory::memory_reader(missing_y.data(), missing_y.size(), "mmCIF"),
            "could not find _atom_site.Cartn_y in '<in memory>'"
        );

        std::string missing_z =
            "loop_\n"
            "_atom_site.type_symbol\n"
            "_atom_site.label_atom_id\n"
            "_atom_site.Cartn_x\n"
            "_atom_site.Cartn_y\n"
            "C CA 1.0 2.0\n";
        CHECK_THROWS_WITH(
            Trajectory::memory_reader(missing_z.data(), missing_z.size(), "mmCIF"),
            "could not find _atom_site.Cartn_z in '<in memory>'"
        );

        std::string duplicate_col =
            "loop_\n"
            "_atom_site.type_symbol\n"
            "_atom_site.type_symbol\n"
            "_atom_site.label_atom_id\n"
            "_atom_site.Cartn_x\n"
            "_atom_site.Cartn_y\n"
            "_atom_site.Cartn_z\n"
            "C CA 1.0 2.0 3.0\n";
        CHECK_THROWS_WITH(
            Trajectory::memory_reader(duplicate_col.data(), duplicate_col.size(), "mmCIF"),
            "duplicate column 'type_symbol' in _atom_site loop of '<in memory>'"
        );

        // Missing label_seq_id or label_entity_id should not dereference end()
        std::string missing_seq_id =
            "loop_\n"
            "_atom_site.type_symbol\n"
            "_atom_site.label_atom_id\n"
            "_atom_site.Cartn_x\n"
            "_atom_site.Cartn_y\n"
            "_atom_site.Cartn_z\n"
            "_atom_site.label_comp_id\n"
            "_atom_site.label_asym_id\n"
            "C CA 1.0 2.0 3.0 ALA A\n";
        auto file_no_seq = Trajectory::memory_reader(
            missing_seq_id.data(), missing_seq_id.size(), "mmCIF"
        );
        auto frame_no_seq = file_no_seq.read();
        CHECK(frame_no_seq.size() == 1);
        CHECK(frame_no_seq.topology().residues().empty());

        std::string missing_entity_id =
            "loop_\n"
            "_atom_site.type_symbol\n"
            "_atom_site.label_atom_id\n"
            "_atom_site.Cartn_x\n"
            "_atom_site.Cartn_y\n"
            "_atom_site.Cartn_z\n"
            "_atom_site.label_comp_id\n"
            "_atom_site.label_asym_id\n"
            "_atom_site.label_seq_id\n"
            "C CA 1.0 2.0 3.0 ALA A .\n";
        auto file_no_ent = Trajectory::memory_reader(
            missing_entity_id.data(), missing_entity_id.size(), "mmCIF"
        );
        auto frame_no_ent = file_no_ent.read();
        CHECK(frame_no_ent.size() == 1);
        CHECK(frame_no_ent.topology().residues().empty());
    }

    SECTION("Short, empty, or loop-terminated model lines") {
        std::string header =
            "loop_\n"
            "_atom_site.type_symbol\n"
            "_atom_site.label_atom_id\n"
            "_atom_site.Cartn_x\n"
            "_atom_site.Cartn_y\n"
            "_atom_site.Cartn_z\n"
            "_atom_site.pdbx_PDB_model_num\n";

        // Empty atom_site loop with pdbx_PDB_model_num
        auto empty_file = Trajectory::memory_reader(header.data(), header.size(), "mmCIF");
        CHECK(empty_file.size() == 1);
        CHECK(empty_file.read().size() == 0);

        // Short first atom line with pdbx_PDB_model_num
        std::string short_first = header + "C CA 1.0\n";
        CHECK_THROWS_WITH(
            Trajectory::memory_reader(short_first.data(), short_first.size(), "mmCIF"),
            "line 'C CA 1.0' has 3 items not 6"
        );

        // Short second atom line with pdbx_PDB_model_num
        std::string short_second = header + "C CA 1.0 2.0 3.0 1\nO O1\n";
        CHECK_THROWS_WITH(
            Trajectory::memory_reader(short_second.data(), short_second.size(), "mmCIF"),
            "line 'O O1' has 2 items not 6"
        );

        // A following loop_ cleanly terminates the atom_site model scan
        std::string loop_after = header + "C CA 1.0 2.0 3.0 1\nloop_\n_other.tag\n";
        auto file_loop = Trajectory::memory_reader(loop_after.data(), loop_after.size(), "mmCIF");
        CHECK(file_loop.size() == 1);
        auto frame_loop = file_loop.read();
        REQUIRE(frame_loop.size() == 1);
        CHECK(frame_loop[0].name() == "CA");

        // Whitespace-only line after header with pdbx_PDB_model_num
        std::string ws_after = header + "   \n";
        auto file_ws = Trajectory::memory_reader(ws_after.data(), ws_after.size(), "mmCIF");
        CHECK(file_ws.size() == 1);
        CHECK(file_ws.read().size() == 0);
    }
}
