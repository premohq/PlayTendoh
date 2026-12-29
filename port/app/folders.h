// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux 6.0: one folder for everything, by kind and then by console (app/system_layout.h's folders.txt
// says where each part is; ps5paths answers from it):
//
//   <data folder>/roms/<console>     the games (the Wii U's, the 3DS's and the Switch's with updates/ and dlc/)
//                 saves/<console>    the saves, and save states in each one's states/
//                 mods/<console>     mods, graphic packs, texture packs and cheats
//                 system/<console>   BIOS, keys and firmware
//                 cores/<emulator>   each emulator's own files: cemu, azahar, melonds, eden
//                 launcher/          the launcher's own: settings, logs, covers, caches, themes, music, amiibo
//
// A new install has it from its first start. An install from before is asked (the launcher, Settings > Game
// files > One folder): Move moves its folders in as the app next starts (Start, from main, before anything
// opens them); Keep leaves every folder where it is, for good, and only what is not there yet goes in the one
// folder. A move only renames, on one drive: a folder whatever its size, in a moment, nothing copied. Each
// console's parts move together: checked before anything moves (a file in the way, another drive: that
// console stays as it is, and says why), written down first (folders-moving.txt: the start after a power cut
// finishes), and a console whose rename fails is put back whole. Nothing is written over or deleted; only
// folders the move empties are removed, and the empty ones earlier starts made. Never moved: a games folder
// the player chose, games anywhere else, and the folders other apps read too (Porpoise X's, the standalone
// N64, NES, Game Boy and GBA apps' unless the player asks, EglantinePS5's, ProsperoEden's). Put back undoes a
// move by folders.txt's renames, which Go back to a version from before needs.

#pragma once

#include <string>
#include <vector>

namespace ps5folders
{
	enum class Request
	{
		None,
		Move,		// every console that can, but the folders other apps read too
		MoveShared, // and those
		Keep,		// every folder where it is
		PutBack,	// what a move moved, back where it was
	};

	struct Rename
	{
		std::string from, to;
	};
	// A part and its folder: where it is (kept there), where it was (moved)
	struct Place
	{
		std::string part, folder;
	};
	// A console's (or an emulator's, or the launcher's) parts: what moving them takes
	struct Group
	{
		std::string name;	  // "wiiu", "3ds", "ds", "switch", "launcher", or a classic's data folder ("PS5SNES")
		std::vector<std::string> consoles; // the sides whose parts these are ("gb", "gbc"); empty for the launcher
		std::vector<Rename> renames;	   // in order
		std::vector<Place> places;		   // each part it has, where it is now
		std::vector<Place> after;		   // where a part sharing another's folder is, once moved ("saves/gbc": saves/gb)
		std::vector<std::string> emptied;  // folders the renames empty, removed then
		bool shared = false;			   // a folder another app reads too: moved only when asked
		std::string blocked;			   // what keeps it where it is: a path in the way, or on another drive
		bool otherDrive = false;
		bool Moves(bool shared) const { return !renames.empty() && blocked.empty() && (shared || !this->shared); }
	};
	struct Plan
	{
		std::vector<Group> groups;
		// Whether a move would move anything (with the folders other apps read too, or without)
		bool Moves(bool shared = false) const;
		bool Shared() const; // whether there are such folders to move
	};

	// What a move would do now: root, the data folder (ps5paths::Root()); console, /data/playtendeux, where the
	// Switch's were whatever root is (Eden's program kept them in /data); the classics' are in /data
	Plan Look(const std::string& root, const std::string& console);

	// The request, for the next start (false when it could not be written)
	bool Ask(const std::string& root, Request request);
	Request Asked(const std::string& root);

	struct Outcome
	{
		Request request = Request::None;
		std::vector<std::string> moved, kept; // the groups' names
		std::string blocked;				  // Put back's: what was in the way, nothing moved
		bool decided = false;				  // folders.txt written at this start
	};
	// At each start (main, after DecideRoot, before an emulator's folder is decided or a file of theirs opened):
	// finishes a move a power cut left, does what was asked, and gives a new install (nothing to move) the one
	// folder. log: the boot log's lines, once it is open
	Outcome Start(const std::string& root, const std::string& console, std::vector<std::string>& log);
}
