// Chemfiles, a modern library for chemistry file reading and writing
// Copyright (C) Guillaume Fraux and contributors -- BSD license
#include "catch.hpp"
#include "helpers.hpp"

#include "chemfiles/files/BinaryFile.hpp"
#include "chemfiles/files/MemoryBuffer.hpp"
#include "chemfiles/Error.hpp"

#include <limits>
#include <memory>
using namespace chemfiles;

#define CHECK_BINARY_ARRAY(_array_)  \
    CHECK(_array_[0] == 0);   \
    CHECK(_array_[1] == 1);   \
    CHECK(_array_[2] == 2);   \
    CHECK(_array_[3] == 3);   \
    CHECK(_array_[4] == 4);   \
    CHECK(_array_[5] == 5);   \
    CHECK(_array_[6] == 6);   \
    CHECK(_array_[7] == 7);   \
    CHECK(_array_[8] == 8);   \
    CHECK(_array_[9] == 9)

static void check_read_binary_file(BinaryFile& file) {
    char buffer[8] = {0};
    file.read_char(buffer, 4);
    CHECK(buffer == std::string("DATA"));

    CHECK(file.read_single_char() == '2');

    CHECK(file.read_single_i16() == -42);
    CHECK(file.read_single_u16() == 42);

    CHECK(file.read_single_i32() == -573);
    CHECK(file.read_single_u32() == 573);

    CHECK(file.read_single_i64() == -123456);
    CHECK(file.read_single_u64() == 123456);

    CHECK(file.read_single_f32() == 33.3f);
    CHECK(file.read_single_f64() == -55.8);

    auto size = file.read_single_i32();
    CHECK(size == 5);
    file.read_char(buffer, static_cast<size_t>(size));
    CHECK(buffer == std::string("hello"));

    int16_t i16[10];
    file.read_i16(i16, 10);
    CHECK_BINARY_ARRAY(i16);

    uint16_t u16[10];
    file.read_u16(u16, 10);
    CHECK_BINARY_ARRAY(u16);

    int32_t i32[10];
    file.read_i32(i32, 10);
    CHECK_BINARY_ARRAY(i32);

    uint32_t u32[10];
    file.read_u32(u32, 10);
    CHECK_BINARY_ARRAY(u32);

    int64_t i64[10];
    file.read_i64(i64, 10);
    CHECK_BINARY_ARRAY(i64);

    uint64_t u64[10];
    file.read_u64(u64, 10);
    CHECK_BINARY_ARRAY(u64);

    float f32[10];
    file.read_f32(f32, 10);
    CHECK_BINARY_ARRAY(f32);

    double f64[10];
    file.read_f64(f64, 10);
    CHECK_BINARY_ARRAY(f64);

    // skip back to the beginning of all the arrays
    file.seek(file.file_size() - 400L);

    std::vector<int16_t> vec_i16(10);
    file.read_i16(vec_i16);
    CHECK_BINARY_ARRAY(vec_i16);

    std::vector<uint16_t> vec_u16(10);
    file.read_u16(vec_u16);
    CHECK_BINARY_ARRAY(vec_u16);

    std::vector<int32_t> vec_i32(10);
    file.read_i32(vec_i32);
    CHECK_BINARY_ARRAY(vec_i32);

    std::vector<uint32_t> vec_u32(10);
    file.read_u32(vec_u32);
    CHECK_BINARY_ARRAY(vec_u32);

    std::vector<int64_t> vec_i64(10);
    file.read_i64(vec_i64);
    CHECK_BINARY_ARRAY(vec_i64);

    std::vector<uint64_t> vec_u64(10);
    file.read_u64(vec_u64);
    CHECK_BINARY_ARRAY(vec_u64);

    std::vector<float> vec_f32(10);
    file.read_f32(vec_f32);
    CHECK_BINARY_ARRAY(vec_f32);

    std::vector<double> vec_f64(10);
    file.read_f64(vec_f64);
    CHECK_BINARY_ARRAY(vec_f64);

    CHECK_THROWS_AS(file.read_single_char(), FileError);
}

static void check_read_skip_binary_file(BinaryFile& file) {
    file.seek(0L);
    file.skip(7L);
    CHECK(file.read_single_u16() == 42);
    file.skip(8L);
    CHECK(file.read_single_i64() == -123456);
    file.skip(341L); // -88B (10*f64 + 2*f32) from end
    CHECK(file.read_single_f32() == 8.0f);
}

TEST_CASE("Read binary files") {
    SECTION("big endian") {
        auto file = BigEndianFile("data/misc/big-endian.dat", File::Mode::READ);
        CHECK(file.file_size() == 454);
        check_read_binary_file(file);
        check_read_skip_binary_file(file);
    }

    SECTION("little endian") {
        auto file = LittleEndianFile("data/misc/little-endian.dat", File::Mode::READ);
        CHECK(file.file_size() == 454);
        check_read_binary_file(file);
        check_read_skip_binary_file(file);
    }
}

static void write_binary_file(BinaryFile& file) {
    file.write_char("ABCD", 4);
    file.write_single_i16(-42);
    file.write_single_u16(42);

    file.write_single_i32(-573);
    file.write_single_u32(573);

    file.write_single_i64(-123456);
    file.write_single_u64(123456);

    file.write_single_f32(33.3f);
    file.write_single_f64(-55.8);

    const std::vector<char> vec_char = {'E', 'F', 'G'};
    file.write_char(vec_char);

    const std::vector<int8_t> vec_i8 = {-117, 122, 27};
    file.write_i8(vec_i8);
    const std::vector<uint8_t> vec_u8 = {11, 250, 27};
    file.write_u8(vec_u8);

    const std::vector<int16_t> vec_i16 = {-32757, 32762, 27};
    file.write_i16(vec_i16);
    const std::vector<uint16_t> vec_u16 = {11, 65530, 27};
    file.write_u16(vec_u16);

    const std::vector<int32_t> vec_i32 = {-2147483637, 2147483642, 27};
    file.write_i32(vec_i32);
    const std::vector<uint32_t> vec_u32 = {11, 4294967290, 27};
    file.write_u32(vec_u32);

    const std::vector<int64_t> vec_i64 = {-9223372036854775797L, 9223372036854775802L, 27L};
    file.write_i64(vec_i64);
    const std::vector<uint64_t> vec_u64 = {11U, 18446744073709551610U, 27U};
    file.write_u64(vec_u64);

    const std::vector<float> vec_f32 = {1.234f, -5.123f, 100.232f};
    file.write_f32(vec_f32);
    const std::vector<double> vec_f64 = {1.234, -5.123, 100.232};
    file.write_f64(vec_f64);
}

TEST_CASE("Write binary files") {
    SECTION("big endian") {
        auto expected = std::vector<uint8_t> {
            'A', 'B', 'C', 'D',
            0xff, 0xd6,
            0x0,  0x2a,
            0xff, 0xff, 0xfd, 0xc3,
            0x0,  0x0,  0x2,  0x3d,
            0xff, 0xff, 0xff, 0xff, 0xff, 0xfe, 0x1d, 0xc0,
            0x0,  0x0,  0x0,  0x0,  0x0,  0x1,  0xe2, 0x40,
            0x42, 0x5, 0x33, 0x33,
            0xc0, 0x4b, 0xe6, 0x66, 0x66, 0x66, 0x66, 0x66,
            'E', 'F', 'G',
            0x8b, 0x7a, 0x1b,
            0x0b, 0xfa, 0x1b,
            0x80, 0x0b, 0x7f, 0xfa, 0x00, 0x1b,
            0x00, 0x0b, 0xff, 0xfa, 0x00, 0x1b,
            // i32 vector
            0x80, 0x00, 0x00, 0x0b,
            0x7f, 0xff, 0xff, 0xfa,
            0x00, 0x00, 0x00, 0x1b,
            // u32 vector
            0x00, 0x00, 0x00, 0x0b,
            0xff, 0xff, 0xff, 0xfa,
            0x00, 0x00, 0x00, 0x1b,
            // i64 vector
            0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0b,
            0x7f, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xfa,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1b,
            // u64 vector
            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0b,
            0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xfa,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1b,
            // float vector
            0x3f, 0x9d, 0xf3, 0xb6,
            0xc0, 0xa3, 0xef, 0x9e,
            0x42, 0xc8, 0x76, 0xc9,
            // double vector
            0x3f, 0xf3, 0xbe, 0x76, 0xc8, 0xb4, 0x39, 0x58,
            0xc0, 0x14, 0x7d, 0xf3, 0xb6, 0x45, 0xa1, 0xcb,
            0x40, 0x59, 0x0e, 0xd9, 0x16, 0x87, 0x2b, 0x02,
        };
        auto expected_2 = expected;
        expected_2.insert(expected_2.end(), expected.begin(), expected.end());

        SECTION("write to file") {
            auto filename = NamedTempPath(".data");
            {
                auto file = BigEndianFile(filename, File::Mode::WRITE);
                write_binary_file(file);
                CHECK(file.file_size() == expected.size());
            }

            auto content = read_binary_file(filename);
            CHECK(content == expected);
        }

        SECTION("write and append") {
            auto filename = NamedTempPath(".data");
            {
                auto file = BigEndianFile(filename, File::Mode::WRITE);
                write_binary_file(file);
                CHECK(file.file_size() == expected.size());
            }

            auto content = read_binary_file(filename);
            CHECK(content == expected);

            {
                auto file = BigEndianFile(filename, File::Mode::APPEND);
                write_binary_file(file);
                CHECK(file.file_size() == expected_2.size());
            }

            content = read_binary_file(filename);
            CHECK(content == expected_2);
        }

        SECTION("append") {
            auto filename = NamedTempPath(".data");
            {
                auto file = BigEndianFile(filename, File::Mode::APPEND);
                write_binary_file(file);
                CHECK(file.file_size() == expected.size());
            }

            auto content = read_binary_file(filename);
            CHECK(content == expected);
        }
    }

    SECTION("little endian") {
        auto expected = std::vector<uint8_t> {
            'A', 'B', 'C', 'D',
            0xd6, 0xff,
            0x2a, 0x0,
            0xc3, 0xfd, 0xff, 0xff,
            0x3d, 0x2,  0x0,  0x0,
            0xc0, 0x1d, 0xfe, 0xff, 0xff, 0xff, 0xff, 0xff,
            0x40, 0xe2, 0x1,  0x0,  0x0,  0x0,  0x0,  0x0,
            0x33, 0x33, 0x5,  0x42,
            0x66, 0x66, 0x66, 0x66, 0x66, 0xe6, 0x4b, 0xc0,
            'E', 'F', 'G',
            0x8b, 0x7a, 0x1b,
            0x0b, 0xfa, 0x1b,
            0x0b, 0x80, 0xfa, 0x7f, 0x1b, 0x00,
            0x0b, 0x00, 0xfa, 0xff, 0x1b, 0x00,
            // i32 vector
            0x0b, 0x00, 0x00, 0x80,
            0xfa, 0xff, 0xff, 0x7f,
            0x1b, 0x00, 0x00, 0x00,
            // u32 vector
            0x0b, 0x00, 0x00, 0x00,
            0xfa, 0xff, 0xff, 0xff,
            0x1b, 0x00, 0x00, 0x00,
            // i64 vector
            0x0b, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80,
            0xfa, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x7f,
            0x1b, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            // u64 vector
            0x0b, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            0xfa, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
            0x1b, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            // float vector
            0xb6, 0xf3, 0x9d, 0x3f,
            0x9e, 0xef, 0xa3, 0xc0,
            0xc9, 0x76, 0xc8, 0x42,
            // double vector
            0x58, 0x39, 0xb4, 0xc8, 0x76, 0xbe, 0xf3, 0x3f,
            0xcb, 0xa1, 0x45, 0xb6, 0xf3, 0x7d, 0x14, 0xc0,
            0x02, 0x2b, 0x87, 0x16, 0xd9, 0x0e, 0x59, 0x40,
        };
        auto expected_2 = expected;
        expected_2.insert(expected_2.end(), expected.begin(), expected.end());

        SECTION("write to file") {
            auto filename = NamedTempPath(".data");
            {
                auto file = LittleEndianFile(filename, File::Mode::WRITE);
                write_binary_file(file);
                CHECK(file.file_size() == expected.size());
            }

            auto content = read_binary_file(filename);
            CHECK(content == expected);
        }

        SECTION("write and append") {
            auto filename = NamedTempPath(".data");
            {
                auto file = LittleEndianFile(filename, File::Mode::WRITE);
                write_binary_file(file);
                CHECK(file.file_size() == expected.size());
            }

            auto content = read_binary_file(filename);
            CHECK(content == expected);

            {
                auto file = LittleEndianFile(filename, File::Mode::APPEND);
                write_binary_file(file);
                CHECK(file.file_size() == expected_2.size());
            }

            content = read_binary_file(filename);
            CHECK(content == expected_2);
        }

        SECTION("append") {
            auto filename = NamedTempPath(".data");
            {
                auto file = LittleEndianFile(filename, File::Mode::APPEND);
                write_binary_file(file);
                CHECK(file.file_size() == expected.size());
            }

            auto content = read_binary_file(filename);
            CHECK(content == expected);
        }
    }
}

TEST_CASE("Read binary files from memory") {
    SECTION("big endian") {
        auto content = read_binary_file("data/misc/big-endian.dat");
        auto memory = std::make_shared<MemoryBuffer>(reinterpret_cast<const char*>(content.data()), content.size());
        auto file = BigEndianFile(memory, File::Mode::READ);
        CHECK(file.file_size() == 454);
        check_read_binary_file(file);
        check_read_skip_binary_file(file);
    }

    SECTION("little endian") {
        auto content = read_binary_file("data/misc/little-endian.dat");
        auto memory = std::make_shared<MemoryBuffer>(reinterpret_cast<const char*>(content.data()), content.size());
        auto file = LittleEndianFile(memory, File::Mode::READ);
        CHECK(file.file_size() == 454);
        check_read_binary_file(file);
        check_read_skip_binary_file(file);
    }
}

TEST_CASE("Seek, skip and read past the end of binary files in memory") {
    const char content[] = "0123456789";
    auto memory = std::make_shared<MemoryBuffer>(content, 10);
    auto file = BigEndianFile(memory, File::Mode::READ);

    CHECK(file.path() == "<in memory>");
    CHECK(file.file_size() == 10);
    CHECK(file.tell() == 0);

    char buffer[4] = {0};
    file.read_char(buffer, 4);
    CHECK(std::string(buffer, 4) == "0123");
    CHECK(file.tell() == 4);

    file.skip(2);
    CHECK(file.tell() == 6);
    file.read_char(buffer, 2);
    CHECK(std::string(buffer, 2) == "67");
    CHECK(file.tell() == 8);

    file.seek(1);
    CHECK(file.tell() == 1);
    CHECK(file.read_single_char() == '1');

    // reading the last byte is fine
    file.seek(9);
    CHECK(file.read_single_char() == '9');
    CHECK(file.tell() == 10);

    // reading past the end fails, and does not move the position
    CHECK_THROWS_WITH(
        file.read_char(buffer, 1),
        "failed to read 1 bytes from the file at '<in memory>': reached end of file"
    );
    CHECK(file.tell() == 10);

    file.seek(8);
    CHECK_THROWS_WITH(
        file.read_char(buffer, 4),
        "failed to read 4 bytes from the file at '<in memory>': reached end of file"
    );
    CHECK(file.tell() == 8);

    // seeking past the end is allowed, but reading there is not
    file.seek(20);
    CHECK(file.tell() == 20);
    CHECK(file.file_size() == 10);
    CHECK_THROWS(file.read_single_char());
}

TEST_CASE("Write to binary files in memory") {
    const char content[] = "0123456789";
    auto memory = std::make_shared<MemoryBuffer>(content, 10);

    CHECK_THROWS_WITH(
        BigEndianFile(memory, File::Mode::WRITE),
        "cannot write (mode 'w') to a binary file in memory"
    );
    CHECK_THROWS_WITH(
        LittleEndianFile(memory, File::Mode::APPEND),
        "cannot append (mode 'a') to a binary file in memory"
    );
}

TEST_CASE("Skip past the end of binary files in memory") {
    const char content[] = "0123456789";
    auto memory = std::make_shared<MemoryBuffer>(content, 10);
    auto file = BigEndianFile(memory, File::Mode::READ);

    file.seek(5);
    // saturates instead of wrapping around, so that the next read still fails
    file.skip(std::numeric_limits<uint64_t>::max());
    CHECK(file.tell() == std::numeric_limits<uint64_t>::max());
    CHECK_THROWS_WITH(
        file.read_single_char(),
        "failed to read 1 bytes from the file at '<in memory>': reached end of file"
    );
}

TEST_CASE("Read from an empty binary file in memory") {
    auto memory = std::make_shared<MemoryBuffer>(static_cast<const char*>(nullptr), 0);
    auto file = LittleEndianFile(memory, File::Mode::READ);

    CHECK(file.file_size() == 0);
    // reading zero bytes never fails, even without a valid source
    CHECK_NOTHROW(file.read_char(nullptr, 0));
    CHECK(file.tell() == 0);

    CHECK_THROWS_WITH(
        file.read_single_char(),
        "failed to read 1 bytes from the file at '<in memory>': reached end of file"
    );
}

TEST_CASE("Move a memory reader over a file reader") {
    auto file = LittleEndianFile("data/misc/little-endian.dat", File::Mode::READ);

    const char content[] = "abcd";
    auto memory = std::make_shared<MemoryBuffer>(content, 4);
    // the reader has a nonzero cursor when it is moved
    auto reader = LittleEndianFile(memory, File::Mode::READ);
    reader.seek(1);
    file = std::move(reader);
    CHECK(file.path() == "<in memory>");
    CHECK(file.file_size() == 4);
    CHECK(file.read_single_char() == 'b');
}

TEST_CASE("Moved binary files keep their path") {
    SECTION("in memory") {
        const char content[] = "0123";
        auto memory = std::make_shared<MemoryBuffer>(content, 4);
        auto original = LittleEndianFile(memory, File::Mode::READ);
        auto moved = std::make_unique<LittleEndianFile>(std::move(original));

        CHECK(moved->path() == "<in memory>");
        char buffer[8] = {0};
        CHECK_THROWS_WITH(
            moved->read_char(buffer, 8),
            "failed to read 8 bytes from the file at '<in memory>': reached end of file"
        );
    }

    SECTION("file") {
        auto original = LittleEndianFile("data/misc/little-endian.dat", File::Mode::READ);
        auto moved = std::make_unique<LittleEndianFile>(std::move(original));

        CHECK(moved->path() == "data/misc/little-endian.dat");
        CHECK(moved->file_size() == 454);
        // the file is 454 bytes long
        moved->seek(450);
        char buffer[8] = {0};
        CHECK_THROWS(moved->read_char(buffer, 8));
    }
}

TEST_CASE("Self move assignment keeps the file") {
    auto file = LittleEndianFile("data/misc/little-endian.dat", File::Mode::READ);
    auto& alias = file;
    file = std::move(alias);

    CHECK(file.path() == "data/misc/little-endian.dat");
    CHECK(file.file_size() == 454);
}
