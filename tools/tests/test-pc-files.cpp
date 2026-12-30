// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: std::filesystem as the app has it, UTF-8 with '/' on every system. On Windows that is another
// library's with its separators changed (pc/CMakeLists.txt), so what the app asks of a path is asked here of both.
// tools/tests/test-pc-files.sh builds and runs it.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>

namespace fs = std::filesystem;

static int s_wrong = 0;

static void Is(const char* what, const std::string& got, const std::string& wanted)
{
	if (got == wanted)
		return;
	std::printf("%s: \"%s\", not \"%s\"\n", what, got.c_str(), wanted.c_str());
	s_wrong++;
}

static std::string Parts(const fs::path& path)
{
	std::string all;
	for (const fs::path& part : path)
		all += "[" + part.string() + "]";
	return all;
}

int main(int, char** argv)
{
#ifdef _WIN32
	const std::string root = "C:/";
	Is("backslashes", fs::path("C:\\games\\nes\\a.nes").string(), "C:/games/nes/a.nes");
	Is("a drive's name", fs::path("C:/games").root_name().string(), "C:");
	Is("a share's file", fs::path("//server/share/a.nes").filename().string(), "a.nes");
	Is("a share's folder", fs::path("//server/share/a.nes").parent_path().string(), "//server/share");
	Is("a drive's parts", Parts("C:/games/a.nes"), "[C:][/][games][a.nes]");
#else
	const std::string root = "/";
#endif
	const fs::path game = root + "games/nes/A game (1).v2.nes";
	Is("filename", game.filename().string(), "A game (1).v2.nes");
	Is("stem", game.stem().string(), "A game (1).v2");
	Is("extension", game.extension().string(), ".nes");
	Is("parent", game.parent_path().string(), root + "games/nes");
	Is("its parent's name", game.parent_path().filename().string(), "nes");
	Is("up to the root", game.parent_path().parent_path().parent_path().string(), root);
	Is("a folder's own name", fs::path(root + "games/nes/").filename().string(), "");
	Is("a relative path's parts", Parts("a/b/c.txt"), "[a][b][c.txt]");
	Is("joined", (fs::path(root + "games") / "nes" / "a.nes").string(), root + "games/nes/a.nes");
	Is("another ending", fs::path(game).replace_extension(".png").string(), root + "games/nes/A game (1).v2.png");
	Is("another name", fs::path(game).replace_filename("b.nes").string(), root + "games/nes/b.nes");
	Is("normal", fs::path(root + "games/./snes/../nes//a.nes").lexically_normal().string(), root + "games/nes/a.nes");
	Is("relative", game.lexically_relative(root + "games").generic_string(), "nes/A game (1).v2.nes");
	Is("relative, beside", fs::path(root + "a/b").lexically_relative(root + "a/c").generic_string(), "../b");

	// and on the disk, with names from anywhere
	const fs::path folder = fs::path(argv[1]) / "files-test";
	fs::remove_all(folder);
	fs::create_directories(folder / "日本語 é" / "deep");
	const fs::path file = folder / "日本語 é" / "ポケ ★.gb";
	std::ofstream(file) << "game";
	std::set<std::string> seen;
	for (const fs::directory_entry& entry : fs::recursive_directory_iterator(folder))
		seen.insert(entry.path().filename().string() + (entry.is_directory() ? "/" : ""));
	Is("files seen", std::to_string(seen.size()), "3");
	Is("by its name", seen.count("ポケ ★.gb") ? "yes" : "no", "yes");
	Is("its size", std::to_string(fs::file_size(file)), "4");
	std::ofstream(folder / "new") << "newer";
	fs::rename(folder / "new", file); // over one that is there
	Is("renamed over it", std::to_string(fs::file_size(file)), "5");
	Is("canonical", fs::weakly_canonical(folder / "日本語 é" / "deep" / ".." / "ポケ ★.gb").filename().string(), "ポケ ★.gb");
#ifndef _WIN32 // longer than Windows' old 260 letters, which it takes only where its owner has turned that on
	fs::path deep = folder;
	for (int i = 0; i < 8; i++)
		deep /= std::string(40, (char)('a' + i));
	fs::create_directories(deep);
	std::ofstream(deep / "far.txt") << "x";
	Is("a long path", fs::is_regular_file(deep / "far.txt") ? "there" : "not there", "there");
#endif
	fs::remove_all(folder);
	Is("removed", fs::exists(folder) ? "there" : "gone", "gone");
	std::printf(s_wrong ? "%d wrong\n" : "paths and files: all as they should be\n", s_wrong);
	return s_wrong ? 1 : 0;
}
