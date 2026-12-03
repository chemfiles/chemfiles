// Chemfiles, a modern library for chemistry file reading and writing
// Copyright (C) Guillaume Fraux and contributors -- BSD license

#ifndef CHEMFILES_TESTS_MEMORY_HELPERS_HPP
#define CHEMFILES_TESTS_MEMORY_HELPERS_HPP

#include <string>
#include <vector>

#include "catch.hpp"
#include "helpers.hpp"
#include "chemfiles.hpp"

// Header-only so that tests using it do not need to link chemfiles through
// the test helpers library.

/// Compare two frames, read from the file and from memory
inline void check_frames_match(const chemfiles::Frame& frame, const chemfiles::Frame& reference) {
    using namespace chemfiles;

    REQUIRE(frame.size() == reference.size());
    CHECK(frame.properties() == reference.properties());
    CHECK(frame.cell().shape() == reference.cell().shape());
    CHECK(approx_eq(frame.cell().lengths(), reference.cell().lengths()));
    CHECK(approx_eq(frame.cell().angles(), reference.cell().angles()));

    bool positions_match = true;
    for (size_t i = 0; i < frame.size(); ++i) {
        positions_match = positions_match && approx_eq(frame.positions()[i], reference.positions()[i]);
    }
    CHECK(positions_match);

    REQUIRE(static_cast<bool>(frame.velocities()) == static_cast<bool>(reference.velocities()));
    if (reference.velocities()) {
        const auto& velocities = *frame.velocities();
        const auto& velocities_ref = *reference.velocities();
        bool velocities_match = velocities.size() == velocities_ref.size();
        for (size_t i = 0; velocities_match && i < velocities.size(); ++i) {
            velocities_match = approx_eq(velocities[i], velocities_ref[i]);
        }
        CHECK(velocities_match);
    }

    const auto& topology = frame.topology();
    const auto& topology_ref = reference.topology();
    REQUIRE(topology.residues().size() == topology_ref.residues().size());
    REQUIRE(topology.bonds().size() == topology_ref.bonds().size());
    for (size_t i = 0; i < frame.size(); ++i) {
        CHECK(frame[i] == reference[i]);
    }
    for (size_t i = 0; i < topology.residues().size(); ++i) {
        CHECK(topology.residues()[i] == topology_ref.residues()[i]);
    }
    for (size_t i = 0; i < topology.bonds().size(); ++i) {
        CHECK(topology.bonds()[i] == topology_ref.bonds()[i]);
    }
}


inline void check_memory_read(const std::string& path, const std::string& format) {
    using namespace chemfiles;

    auto content = read_binary_file(path);
    const auto* data = reinterpret_cast<const char*>(content.data());

    // read every reference frame once: reading the same frame twice from a
    // TPR trajectory is not supported (it throws std::bad_alloc, also when
    // reading from a file)
    auto file = Trajectory(path);
    CHECK(file.size() > 0);
    std::vector<Frame> reference;
    for (size_t i = 0; i < file.size(); ++i) {
        reference.push_back(file.read_at(i));
    }

    // sequential reads from memory
    auto memory_file = Trajectory::memory_reader(data, content.size(), format);
    REQUIRE(memory_file.size() == file.size());
    for (size_t i = 0; i < reference.size(); ++i) {
        check_frames_match(memory_file.read(), reference[i]);
    }

    // random access from memory, in reverse order
    auto memory_random = Trajectory::memory_reader(data, content.size(), format);
    for (size_t i = reference.size(); i-- > 0;) {
        check_frames_match(memory_random.read_at(i), reference[i]);
    }

    // read-only, and no compression, in memory
    CHECK_THROWS_WITH(Trajectory::memory_writer(format), "the " + format + " format cannot write to memory");
    CHECK_THROWS_AS(Trajectory::memory_writer(format), FormatError);
    CHECK_THROWS_AS(Trajectory::memory_reader(data, content.size(), format + " / GZ"), FormatError);
}

#endif
