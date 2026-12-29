// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PS5-ECAM: what the launchers do besides drawing (actions.h), moved unchanged from launcher.cpp.

#include "actions.h"
#include "../app/game_archives.h"
#include "../app/lang.h"
#include "../app/log_places.h"
#include "../app/netfs.h"
#include "../app/paths.h"
#include "../eden/library.h"
#include "../eglantine/launch.h"
#include "../retro/porpoise_settings.h"
#include "../retro/registry.h"
#include "../ps5/kernel.h"
#include "../ps5/log.h"

#include <algorithm>
#include <arpa/inet.h>
#include <cctype>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <netinet/in.h>
#include <set>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

namespace ps5actions
{
	using ps5lang::Tr;
	using ps5lang::TrC;
	using ps5lang::TrF;
	using ps5lang::TrFC;
	using ps5lang::TrMarkC;
	using ps5lang::TrP;

	std::string Hex(uint64_t value)
	{
		return fmt::format("{:016X}", value);
	}

	// A path that fits a label: its end is what tells folders apart.
	std::string ShortPath(const std::string& path, size_t limit)
	{
		return path.size() <= limit ? path : "..." + path.substr(path.size() - (limit - 3));
	}

	std::string Lower(std::string text)
	{
		for (char& c : text)
			c = (char)std::tolower((unsigned char)c);
		return text;
	}

	std::string Upper(std::string text)
	{
		for (char& c : text)
			c = (char)std::toupper((unsigned char)c);
		return text;
	}

	std::string Gigabytes(uint64_t bytes)
	{
		// tr: a size in gigabytes, as in 2.4 GB
		return TrFC("size", "{0} GB", ps5lang::Decimal(bytes / 1e9, 1));
	}

	std::string SizeWords(uint64_t bytes)
	{
		if (bytes >= 1000000000ull)
			return Gigabytes(bytes);
		if (bytes >= 1000000ull)
			// tr: a size in megabytes, as in 4.1 MB
			return TrFC("size", "{0} MB", ps5lang::Decimal(bytes / 1e6, 1));
		// tr: a size in kilobytes, as in 12 KB
		return TrFC("size", "{0} KB", std::max<uint64_t>(1, (bytes + 999) / 1000));
	}

	// "a  /  b  /  c" from the parts that are not empty
	std::string Join(std::initializer_list<std::string> parts, const char* between)
	{
		std::string out;
		for (const std::string& part : parts)
			if (!part.empty())
				out += (out.empty() ? "" : between) + part;
		return out;
	}

	// A folder's entry as a path; an entry that is a path already (a drive's, below) stays one
	std::string JoinPath(const std::string& folder, const std::string& name)
	{
		if (name.starts_with('/'))
			return name;
		return folder == "/" ? "/" + name : folder + "/" + name;
	}

	std::string ConsoleRoot()
	{
		return ps5paths::ConsoleRoot();
	}

	// A drive mounted at path: a folder on a file system of its own, not /mnt's. An empty mount point
	// (/mnt/usb0 with the drive in another port) is /mnt's, and what is written there never reaches a drive
	static bool MountedDrive(const std::string& path)
	{
		struct stat info{}, mnt{};
		if (!ConsoleRoot().empty()) // the preview's stand-ins: folders on the PC's disk
			return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
		return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode) && (stat("/mnt", &mnt) != 0 || info.st_dev != mnt.st_dev);
	}

	// The drives plugged in (USB, and the PS5's extended storage), for the folder browser to list
	// first: otherwise reached only by climbing to / and into /mnt
	std::vector<std::string> ConnectedDrives()
	{
#ifdef PLAYTENDEUX_DESKTOP
		return ps5paths::DesktopDrives(); // a computer's own disks and USB sticks
#endif
		std::vector<std::string> drives;
		const std::string mnt = ConsoleRoot() + "/mnt";
		for (int i = 0; i < 8; i++)
			drives.push_back(fmt::format("{}/usb{}", mnt, i));
		drives.push_back(mnt + "/ext0");
		drives.push_back(mnt + "/ext1");
		std::erase_if(drives, [](const std::string& drive) { return !MountedDrive(drive); });
		return drives;
	}

	std::string PlaceName(const std::string& folder)
	{
		for (const std::string& drive : ConnectedDrives())
			if (folder == drive || folder.starts_with(drive + "/"))
			{
				std::string place = DriveName(drive);
				for (char c : folder.substr(drive.size()))
					place += c == '/' ? std::string(" / ") : std::string(1, c);
				return place;
			}
		// the preview's stand-in for the console's /: the console's own path
		const std::string root = ConsoleRoot();
		if (!root.empty() && folder.starts_with(root + "/"))
			return folder.substr(root.size());
		return folder;
	}

	// from copied to to, and on the drive when it returns true: written out (fsync) and closed, so a drive
	// taken out after the row says so has the file
	static bool CopyFile(const std::string& from, const std::string& to)
	{
		std::ifstream in(from, std::ios::binary);
		if (!in)
			return false;
		const int out = open(to.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
		if (out < 0)
			return false;
		bool ok = true;
		char buffer[1 << 16];
		while (ok && in)
		{
			in.read(buffer, sizeof(buffer));
			for (std::streamsize done = 0, got = in.gcount(); ok && done < got;)
			{
				const ssize_t wrote = write(out, buffer + done, (size_t)(got - done));
				ok = wrote > 0;
				done += ok ? wrote : 0;
			}
		}
		ok = ok && !in.bad() && fsync(out) == 0;
		return close(out) == 0 && ok;
	}

	ps5logplaces::Roots LogRoots()
	{
		ps5logplaces::Roots roots;
		roots.logs = ps5paths::Logs();
		roots.cemu = ps5paths::CemuRoot();
		roots.azahar = ps5paths::Azahar();
		roots.eden = ps5paths::Eden();
		roots.edenLogs = ps5eden::LogsFolder();
		roots.eglantine = ps5eglantine::DataFolder();
		roots.porpoise = ps5porpoise::Data();
		roots.esde = ps5paths::Launcher() + "/es-de"; // its program's home (port/esde/ps5/main_ecam.cpp)
		roots.sandbox = ps5paths::SandboxDownload();
		// the sides' programs of their own, but Porpoise (above): by their folder's name, as a report names them
		auto program = [&](const ps5retro::Backend& backend) {
			const std::string runtime = backend.runtime;
			const size_t end = runtime.rfind('/'), start = end == std::string::npos || end == 0 ? std::string::npos : runtime.rfind('/', end - 1);
			if (start == std::string::npos || !*backend.data || std::string(backend.data) == ps5porpoise::Data())
				return;
			const std::string name = runtime.substr(start + 1, end - start - 1);
			if (std::none_of(roots.programs.begin(), roots.programs.end(), [&](const auto& one) { return one.first == name; }))
				roots.programs.emplace_back(name, backend.data);
		};
		for (int side = ps5retro::kFirst; side < ps5retro::kSideCount; side++)
		{
			program(ps5retro::BackendFor(side, 0));
			if (ps5retro::AlternativeOf(side))
				program(ps5retro::BackendFor(side, 1));
		}
		return roots;
	}

	// Diagnostics > Copy logs to USB: what a report needs, in a folder of its own on the first
	// USB drive that takes one. What it did, as the row shows it.
	std::string CopyLogsToUsb()
	{
		ps5log::FlushAll(); // the boot log as it stands, all of it
		char stamp[32] = "logs";
		const std::time_t now = std::time(nullptr);
		if (const std::tm* local = std::localtime(&now))
			std::strftime(stamp, sizeof(stamp), "%Y-%m-%d-%H%M%S", local);
		const std::string logs = ps5paths::Logs();
		// the launcher's: its boot log and the sessions' before (port/ps5/log.cpp), each with Cemu's log of it,
		// and the settings
		std::vector<std::string> files = {logs + "/boot.log", ps5paths::LauncherSettings(), ps5paths::CemuRoot() + "/settings.xml"};
		for (const char* age : {"prev", "2", "3", "4"})
		{
			files.push_back(fmt::format("{}/boot.{}.log", logs, age));
			files.push_back(fmt::format("{}/cemu.{}.txt", logs, age));
		}
		// and every emulator's own (app/log_places.h): Cemu's, Azahar's (its log of the session before too:
		// Azahar renames it .old.txt as it starts, #45), Eden's and Lichii's logs/ and core logs, Porpoise's,
		// EmulationStation's, the N64's and the NES's programs', and what they keep in the app's sandbox
		std::vector<ps5logplaces::Place> places;
		const ps5logplaces::Roots roots = LogRoots();
		for (const std::string& emulator : ps5logplaces::Emulators(roots))
			for (const ps5logplaces::Place& place : ps5logplaces::For(emulator, roots))
				places.push_back(place);
		const std::vector<ps5logplaces::Found> found = ps5logplaces::Find(places);
		for (int drive = 0; drive < 8; drive++)
		{
			const std::string name = fmt::format("Playtendeux-logs-{}", stamp), folder = fmt::format("/mnt/usb{}/{}", drive, name);
			if (!MountedDrive(fmt::format("/mnt/usb{}", drive)) || mkdir(folder.c_str(), 0777) != 0)
				continue;
			int copied = 0;
			std::set<std::string> done;
			for (const std::string& file : files)
				if (IsFile(file) && done.insert(file).second && CopyFile(file, folder + file.substr(file.find_last_of('/'))))
					copied++;
			for (const ps5logplaces::Found& log : found)
				if (done.insert(log.path).second && CopyFile(log.path, folder + "/" + log.copy))
					copied++;
			// the folder's entry on the drive too
			if (const int entry = open(folder.c_str(), O_RDONLY); entry >= 0)
			{
				fsync(entry);
				close(entry);
			}
			sync();
			ps5log::Line("[launcher] {} log files copied to {}", copied, folder);
			// the folder's name with the count, to find it on the drive
			// tr: {1} is the USB drive's number
			return TrP(copied, "{0} file to USB drive {1}", "{0} files to USB drive {1}", drive + 1) + " · " + name;
		}
		ps5log::Line("[launcher] no USB drive took the logs");
		return Tr("No USB drive found");
	}

	// Diagnostics > Clear shader caches, for the side it is on: Cemu's (its transferable,
	// precompiled and driver caches: the .bin files, so a copy set aside by hand stays) or
	// Azahar's. Every game builds its shaders again as it meets them.
	std::string ClearShaderCaches(bool n3ds)
	{
		namespace fs = std::filesystem;
		const std::string folder = n3ds ? ps5paths::Azahar() + "/shaders" : ps5paths::CemuCache() + "/shaderCache";
		std::error_code ec;
		int files = 0;
		uintmax_t bytes = 0;
		std::vector<fs::path> doomed;
		for (auto it = fs::recursive_directory_iterator(folder, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
			if (it->is_regular_file(ec) && (n3ds || it->path().extension() == ".bin"))
				doomed.push_back(it->path());
		for (const fs::path& file : doomed)
		{
			const uintmax_t size = fs::file_size(file, ec);
			if (fs::remove(file, ec))
			{
				files++;
				bytes += ec ? 0 : size;
			}
		}
		ps5log::Line("[launcher] shader caches cleared in {}: {} files, {} MiB", folder, files, bytes >> 20);
		return files ? TrP(files, "{0} file deleted ({1} MB)", "{0} files deleted ({1} MB)", bytes / 1000000) : std::string(Tr("None to delete"));
	}

	// How the browser names a drive: "USB drive 1", "Extended storage 1"
	std::string DriveName(const std::string& path)
	{
#ifdef PLAYTENDEUX_DESKTOP
		// a computer's disk: its name (a volume's label, a Windows drive's letter)
		for (const std::string& drive : ps5paths::DesktopDrives())
			if (path == drive)
			{
				const std::string name = std::filesystem::path(drive).filename().string();
				return name.empty() ? drive : name;
			}
#endif
		const std::string mnt = ConsoleRoot() + "/mnt/";
		if (path.starts_with(mnt + "usb"))
			return TrF("USB drive {0}", std::atoi(path.c_str() + mnt.size() + 3) + 1);
		if (path.starts_with(mnt + "ext"))
			return TrF("Extended storage {0}", std::atoi(path.c_str() + mnt.size() + 3) + 1);
		if (path.starts_with("/net/"))
			return path.substr(5, path.find('/', 5) == std::string::npos ? std::string::npos : path.find('/', 5) - 5); // a share, by its name
		return path;
	}

	std::string ParentPath(const std::string& folder)
	{
		const size_t slash = folder.find_last_of('/');
		return slash == 0 || slash == std::string::npos ? "/" : folder.substr(0, slash);
	}

	bool IsFolder(const std::string& path)
	{
		struct stat info{};
		return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
	}

	bool IsFile(const std::string& path)
	{
		struct stat info{};
		return stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode);
	}

	// The names of a folder's subfolders (folders) or files, sorted without regard to case. An
	// entry that cannot be read is skipped: the browser walks the whole console filesystem.
	std::vector<std::string> ListEntries(const std::string& path, bool folders, bool& ok)
	{
		ok = false;
		std::vector<std::string> names;
		// a network share's, from the share layer (app/netfs.h): its open() takes a share's files only,
		// and sceKernelGetdents knows nothing of /net, so a share's tab never opened (#49)
		if (ps5netfs::is_net(path))
		{
			std::vector<ps5netfs::Entry> entries;
			if (!ps5netfs::list(path, entries))
				return names;
			for (const ps5netfs::Entry& entry : entries)
				if (entry.is_dir == folders)
					names.push_back(entry.name);
			ok = true;
			std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) { return Lower(a) < Lower(b); });
			return names;
		}
		// an entry, by its name and its type as the folder gives it
		auto take = [&](const std::string& entry, uint8_t type) {
			if (entry.empty() || entry == "." || entry == "..")
				return;
			bool isFolder = type == DT_DIR, isFile = type == DT_REG;
			if (type == DT_UNKNOWN || type == DT_LNK)
			{
				const std::string full = JoinPath(path, entry);
				isFolder = IsFolder(full);
				isFile = IsFile(full);
			}
			if (folders ? isFolder : isFile)
				names.push_back(entry);
		};
#ifdef PLAYTENDEUX_SWITCH2
		// the Switch 2's C library reads a folder with readdir, and has no sceKernelGetdents (switch2/system.cpp)
		DIR* dir = opendir(path.c_str());
		if (!dir)
			return names;
		while (const dirent* entry = readdir(dir))
			take(entry->d_name, entry->d_type);
		closedir(dir);
		ok = true;
#else
		const int fd = open(path.c_str(), O_RDONLY | O_DIRECTORY);
		if (fd < 0)
			return names;
		std::vector<char> buffer(65536);
		for (;;)
		{
			const int count = sceKernelGetdents(fd, buffer.data(), (int)buffer.size());
			if (count == 0)
			{
				ok = true;
				break;
			}
			if (count < 0 || count > (int)buffer.size())
				break;
			for (size_t offset = 0; offset + offsetof(dirent, d_name) < (size_t)count;)
			{
				uint16_t length;
				uint8_t type;
				std::memcpy(&length, buffer.data() + offset + offsetof(dirent, d_reclen), sizeof(length));
				std::memcpy(&type, buffer.data() + offset + offsetof(dirent, d_type), sizeof(type));
				if (length <= offsetof(dirent, d_name) || offset + length > (size_t)count)
					break;
				const char* name = buffer.data() + offset + offsetof(dirent, d_name);
				const std::string entry(name, strnlen(name, length - offsetof(dirent, d_name)));
				offset += length;
				take(entry, type);
			}
		}
		close(fd);
#endif
		std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) { return Lower(a) < Lower(b); });
		return names;
	}

	bool Has3dsExtension(const std::string& name)
	{
		const std::string lower = Lower(name);
		for (const char* extension : {".3ds", ".cci", ".cxi", ".cia", ".3dsx", ".app", ".elf", ".axf", ".z3ds", ".zcci", ".zcxi", ".z3dsx", ".zcia"})
			if (lower.size() > std::strlen(extension) && lower.ends_with(extension))
				return true;
		// a game in an archive, as each side's library reads one (app/game_archives.h): by its name only
		return ps5archive::IsArchive(name);
	}

	bool HasDsExtension(const std::string& name)
	{
		const std::string lower = Lower(name);
		for (const char* extension : {".nds", ".srl", ".dsi"})
			if (lower.size() > std::strlen(extension) && lower.ends_with(extension))
				return true;
		return ps5archive::IsArchive(name);
	}

	// The 3DS games right in a folder (Azahar's library looks in the folders in it too). -1: unreadable.
	int Count3dsGames(const std::string& folder)
	{
		bool ok = false;
		const auto files = ListEntries(folder, false, ok);
		return ok ? (int)std::count_if(files.begin(), files.end(), Has3dsExtension) : -1;
	}

	// The DS games right in a folder (the DS side's library looks in the folders in it too). -1: unreadable.
	int CountDsGames(const std::string& folder)
	{
		bool ok = false;
		const auto files = ListEntries(folder, false, ok);
		return ok ? (int)std::count_if(files.begin(), files.end(), HasDsExtension) : -1;
	}

	// The games of one of ps5retro::kSystems' sides in a folder and the folders right in it (its library
	// looks deeper; one level holds a game in a folder of its own, "Title [RMCE01]/RMCE01.wbfs"). -1: unreadable.
	int CountRetroGames(int side, const std::string& folder)
	{
		const std::string_view key = ps5retro::Of(side).key;
		bool ok = false;
		int count = 0;
		for (const auto& name : ListEntries(folder, false, ok))
			count += ps5retro::HasExtension(key, name);
		if (!ok)
			return -1;
		for (const auto& sub : ListEntries(folder, true, ok))
		{
			bool read = false;
			for (const auto& name : ListEntries(JoinPath(folder, sub), false, read))
				count += ps5retro::HasExtension(key, name);
		}
		return count;
	}

	// What Cemu would find in a folder: Wii U images and executables, and folders that hold an
	// unpacked game (code, content, meta) or an installable one (title.tmd); and archives, which may hold
	// an unpacked game (app/wiiu_archives.h). -1: unreadable.
	int CountGames(const std::string& folder)
	{
		bool ok = false;
		int count = 0;
		for (const auto& name : ListEntries(folder, false, ok))
		{
			const std::string lower = Lower(name);
			if (ps5archive::IsArchive(name))
				count++;
			else
				for (const char* extension : {".wua", ".wud", ".wux", ".rpx", ".elf", ".wuhb"})
					if (lower.size() > std::strlen(extension) && lower.ends_with(extension))
					{
						count++;
						break;
					}
		}
		if (!ok)
			return -1;
		for (const auto& name : ListEntries(folder, true, ok))
		{
			const std::string path = JoinPath(folder, name);
			if (IsFolder(path + "/code") || IsFile(path + "/title.tmd"))
				count++;
			else
			{
				// Code in capitals, as some dumps name it (Cemu reads it so: patches/cemu 0053)
				bool read = false;
				const auto parts = ListEntries(path, true, read);
				count += std::any_of(parts.begin(), parts.end(), [](const std::string& part) { return Lower(part) == "code"; });
			}
		}
		return count;
	}

	const char* TypeName(ps5emu::EmulatedType type)
	{
		switch (type)
		{
		// tr: the Wii U's controllers, by the names Nintendo gave them in the language
		case ps5emu::EmulatedType::GamePad: return Tr("Wii U GamePad");
		case ps5emu::EmulatedType::Pro: return Tr("Wii U Pro Controller");
		case ps5emu::EmulatedType::Classic: return Tr("Classic Controller");
		case ps5emu::EmulatedType::Wiimote: return Tr("Wii Remote");
		case ps5emu::EmulatedType::Nunchuk: return Tr("Wii Remote + Nunchuk");
		// tr: an original Wii Remote through a DolphinBar, not the DualSense playing one
		case ps5emu::EmulatedType::RealWiimote: return Tr("Real Wii Remote");
		case ps5emu::EmulatedType::RealNunchuk: return Tr("Real Wii Remote + Nunchuk");
		case ps5emu::EmulatedType::None: break;
		}
		return Tr("No controller");
	}

	const char* KindName(ps5emu::InstallCandidate::Kind kind)
	{
		switch (kind)
		{
		// tr: what an install is
		case ps5emu::InstallCandidate::Kind::Game: return Tr("Game");
		case ps5emu::InstallCandidate::Kind::Update: return Tr("Update");
		case ps5emu::InstallCandidate::Kind::Dlc: return Tr("DLC");
		case ps5emu::InstallCandidate::Kind::System: return Tr("System title");
		case ps5emu::InstallCandidate::Kind::None: break;
		}
		return "";
	}

	// An IPv4 address's four numbers, from "a.b.c.d". False when it is not one.
	bool ParseAddress(const std::string& text, std::array<int, 4>& octets)
	{
		unsigned a, b, c, d;
		char extra;
		if (std::sscanf(text.c_str(), "%u.%u.%u.%u%c", &a, &b, &c, &d, &extra) != 4 || a > 255 || b > 255 || c > 255 || d > 255)
			return false;
		octets = {(int)a, (int)b, (int)c, (int)d};
		return true;
	}

	// The PS5's own address, a first guess at the 3DS's on the same network: the one a UDP socket
	// would send from (connecting a UDP socket sends nothing).
	std::array<int, 4> OwnAddress()
	{
		std::array<int, 4> octets{192, 168, 1, 2};
		const int fd = socket(AF_INET, SOCK_DGRAM, 0);
		if (fd < 0)
			return octets;
		sockaddr_in to{};
		to.sin_family = AF_INET;
		to.sin_port = htons(53);
		to.sin_addr.s_addr = htonl(0x08080808);
		sockaddr_in from{};
		socklen_t length = sizeof(from);
		if (connect(fd, (const sockaddr*)&to, sizeof(to)) == 0 && getsockname(fd, (sockaddr*)&from, &length) == 0 &&
			from.sin_addr.s_addr != 0)
		{
			const uint32_t address = ntohl(from.sin_addr.s_addr);
			for (int i = 0; i < 4; i++)
				octets[i] = (int)((address >> (24 - 8 * i)) & 255);
		}
		close(fd);
		return octets;
	}

	// The DualSense input pressed now, or None. Sticks and triggers count past halfway.
	ps5emu::PadInput Pressed(const ps5pad::Data& data)
	{
		using ps5emu::PadInput;
		static constexpr std::pair<uint32_t, PadInput> kButtons[] = {
			{ps5pad::kCross, PadInput::Cross}, {ps5pad::kCircle, PadInput::Circle}, {ps5pad::kSquare, PadInput::Square},
			{ps5pad::kTriangle, PadInput::Triangle}, {ps5pad::kL1, PadInput::L1}, {ps5pad::kR1, PadInput::R1},
			{ps5pad::kL3, PadInput::L3}, {ps5pad::kR3, PadInput::R3}, {ps5pad::kCreate, PadInput::Create},
			{ps5pad::kOptions, PadInput::Options}, {ps5pad::kUp, PadInput::Up}, {ps5pad::kDown, PadInput::Down},
			{ps5pad::kLeft, PadInput::Left}, {ps5pad::kRight, PadInput::Right},
		};
		for (const auto& [mask, input] : kButtons)
			if (data.buttons & mask)
				return input;
		if (data.l2 > 160 || (data.buttons & ps5pad::kL2))
			return PadInput::L2;
		if (data.r2 > 160 || (data.buttons & ps5pad::kR2))
			return PadInput::R2;
		if (data.leftY < 40) return PadInput::LeftStickUp;
		if (data.leftY > 215) return PadInput::LeftStickDown;
		if (data.leftX < 40) return PadInput::LeftStickLeft;
		if (data.leftX > 215) return PadInput::LeftStickRight;
		if (data.rightY < 40) return PadInput::RightStickUp;
		if (data.rightY > 215) return PadInput::RightStickDown;
		if (data.rightX < 40) return PadInput::RightStickLeft;
		if (data.rightX > 215) return PadInput::RightStickRight;
		return PadInput::None;
	}

	// A CIA's kind, from its title ID's high half
	const char* CiaKind(uint64_t titleId)
	{
		switch (titleId >> 32)
		{
		case 0x00040000: return Tr("Game");
		case 0x0004000E: return Tr("Update");
		case 0x0004008C: return Tr("DLC");
		case 0x00040002: return Tr("Demo");
		default: return (titleId >> 32 & 0x10) ? Tr("System title") : Tr("Title");
		}
	}

	std::string ButtonName(const std::string& english)
	{
		// tr: buttons and sticks: the DualSense's, the Wii U's controllers' and the 3DS's (single letters
		// such as A, ZL or L1 are not looked up)
		static constexpr const char* kNames[] = {TrMarkC("button", "Cross"), TrMarkC("button", "Circle"), TrMarkC("button", "Square"),
			TrMarkC("button", "Triangle"), TrMarkC("button", "Create"), TrMarkC("button", "Options"), TrMarkC("button", "Touchpad"),
			TrMarkC("button", "D-pad up"), TrMarkC("button", "D-pad down"), TrMarkC("button", "D-pad left"), TrMarkC("button", "D-pad right"),
			TrMarkC("button", "Left stick up"), TrMarkC("button", "Left stick down"), TrMarkC("button", "Left stick left"),
			TrMarkC("button", "Left stick right"), TrMarkC("button", "Left stick click"), TrMarkC("button", "Right stick up"),
			TrMarkC("button", "Right stick down"), TrMarkC("button", "Right stick left"), TrMarkC("button", "Right stick right"),
			TrMarkC("button", "Right stick click"), TrMarkC("button", "Circle pad up"), TrMarkC("button", "Circle pad down"),
			TrMarkC("button", "Circle pad left"), TrMarkC("button", "Circle pad right"), TrMarkC("button", "C-stick up"),
			TrMarkC("button", "C-stick down"), TrMarkC("button", "C-stick left"), TrMarkC("button", "C-stick right"),
			TrMarkC("button", "Nunchuk stick up"), TrMarkC("button", "Nunchuk stick down"), TrMarkC("button", "Nunchuk stick left"),
			TrMarkC("button", "Nunchuk stick right"), TrMarkC("button", "Nunchuk C"), TrMarkC("button", "Nunchuk Z"), TrMarkC("button", "Home"),
			TrMarkC("button", "Start"), TrMarkC("button", "Select"), TrMarkC("button", "+ (Start)"), TrMarkC("button", "- (Select)"),
			TrMarkC("button", "Blow into the mic"), TrMarkC("button", "Show the GamePad's screen"), TrMarkC("button", "None"),
			// tr: the 3DS's and the DS's actions a DualSense button can be given: a touch of the touch screen
			// where the touchpad's cursor is, the game run fast while it is held, the game run fast from one
			// press to the next, the game run back
			TrMarkC("button", "Touch at the cursor"), TrMarkC("button", "Fast forward"), TrMarkC("button", "Fast forward, on and off"),
			TrMarkC("button", "Rewind")};
		(void)kNames;
		return english.size() <= 3 ? english : TrC("button", english);
	}
}
