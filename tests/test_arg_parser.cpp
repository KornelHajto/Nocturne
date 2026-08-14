// tests/test_arg_parser.cpp
#include <gtest/gtest.h>
#include "arg_parser.h"

TEST(ArgParser, NoArgs) {
    const char* argv[] = {"nocturne"};
    auto opts = parse_args(std::span<const char*>(argv, 1));
    EXPECT_FALSE(opts.help);
    EXPECT_FALSE(opts.version);
    EXPECT_TRUE(opts.scan_path.empty());
    EXPECT_TRUE(opts.db_path.empty());
    EXPECT_EQ(opts.threads, 0);
}

TEST(ArgParser, HelpLong) {
    const char* argv[] = {"nocturne", "--help"};
    auto opts = parse_args(std::span<const char*>(argv, 2));
    EXPECT_TRUE(opts.help);
}

TEST(ArgParser, HelpShort) {
    const char* argv[] = {"nocturne", "-h"};
    auto opts = parse_args(std::span<const char*>(argv, 2));
    EXPECT_TRUE(opts.help);
}

TEST(ArgParser, VersionLong) {
    const char* argv[] = {"nocturne", "--version"};
    auto opts = parse_args(std::span<const char*>(argv, 2));
    EXPECT_TRUE(opts.version);
}

TEST(ArgParser, VersionShort) {
    const char* argv[] = {"nocturne", "-v"};
    auto opts = parse_args(std::span<const char*>(argv, 2));
    EXPECT_TRUE(opts.version);
}

TEST(ArgParser, ScanPath) {
    const char* argv[] = {"nocturne", "--scan", "/tmp/test"};
    auto opts = parse_args(std::span<const char*>(argv, 3));
    EXPECT_EQ(opts.scan_path, "/tmp/test");
}

TEST(ArgParser, DbPath) {
    const char* argv[] = {"nocturne", "--db", "/tmp/sigs.ndb"};
    auto opts = parse_args(std::span<const char*>(argv, 3));
    EXPECT_EQ(opts.db_path, "/tmp/sigs.ndb");
}

TEST(ArgParser, Threads) {
    const char* argv[] = {"nocturne", "--threads", "4"};
    auto opts = parse_args(std::span<const char*>(argv, 3));
    EXPECT_EQ(opts.threads, 4);
}

TEST(ArgParser, Combined) {
    const char* argv[] = {"nocturne", "--scan", "/home", "--threads", "8", "--db", "/data/sigs.ndb"};
    auto opts = parse_args(std::span<const char*>(argv, 7));
    EXPECT_EQ(opts.scan_path, "/home");
    EXPECT_EQ(opts.threads, 8);
    EXPECT_EQ(opts.db_path, "/data/sigs.ndb");
}
