/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// A tiny test framework: CHECK(cond) records a failure and keeps going, TEST(name) registers a test.
#pragma once
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

struct TestCase { const char* name; std::function<void()> fn; };
inline std::vector<TestCase>& all_tests() { static std::vector<TestCase> t; return t; }
inline int& failures() { static int f = 0; return f; }
struct TestReg { TestReg(const char* n, std::function<void()> f) { all_tests().push_back({n, std::move(f)}); } };

#define TEST(name) static void name(); static TestReg reg_##name(#name, name); static void name()
#define CHECK(cond) do { if (!(cond)) { failures()++; std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_MSG(cond, ...) do { if (!(cond)) { failures()++; std::printf("  FAIL %s:%d  %s  ", __FILE__, __LINE__, #cond); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)
