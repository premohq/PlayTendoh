// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Shared with Eden's separate executable. Discovery reads only; migration activates verified copies.
#ifndef ECAM_SYSTEM_LAYOUT_H
#define ECAM_SYSTEM_LAYOUT_H
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <initializer_list>
#include <string>
#include <sys/stat.h>
#include <utility>
#include <vector>
// ShadowMountPlus's record of the folder the app is mounted from, and where the console mounts drives
// (tests give their own)
#ifndef ECAM_MOUNT_RECORD
#define ECAM_MOUNT_RECORD "/user/app/PPSA99360/mount.lnk"
#endif
#ifndef ECAM_DRIVES
#define ECAM_DRIVES "/mnt"
#endif
namespace ecam_layout
{
    // The launcher's data folder at the top of the drive the app is installed on (its DecideRoot):
    // the app's name (6.0; PS5CEMU-HAR-data before it, which the app moves into it at a start)
    inline constexpr const char* kDriveData = "Playtendeux-data";
    inline constexpr const char* kMarker = ".ecam-separated-v2";
    inline constexpr const char* kVersion = "ecam-system-layout-v2\n";
    inline std::string Parent(const std::string& path)
    {
        const size_t end = path.find_last_of('/');
        return end == 0 ? "/" : path.substr(0, end);
    }
    inline std::string Sibling(const std::string& shared, const char* system)
    {
        const std::string parent = Parent(shared);
        return parent + (parent == "/" ? "" : "/") + system;
    }
    // Whether a path says where it is by itself: from /, or on Windows (the PC app) from a drive's letter
    inline bool Full(const std::string& path)
    {
#ifdef _WIN32
        if (path.size() > 2 && path[1] == ':' && path[2] == '/' && ((path[0] | 0x20) >= 'a' && (path[0] | 0x20) <= 'z')) return true;
#endif
        return !path.empty() && path[0] == '/';
    }
    // A path's own status, a link's rather than its target's. ShadowMountPlus 1.7 mounts /data into an
    // app without a HEN with lstat refused (EPERM) and stat answered: there, stat's, as nothing on /data
    // is a link
    inline int Status(const std::string& path, struct stat& info)
    {
        if (lstat(path.c_str(), &info) == 0) return 0;
        return errno == EPERM ? stat(path.c_str(), &info) : -1;
    }
    inline bool Present(const std::string& path)
    {
        struct stat info{};
        return Status(path, info) == 0 || (errno != ENOENT && errno != ENOTDIR);
    }
    inline bool Activated(const std::string& directory)
    {
        if (FILE* file = std::fopen((directory + "/" + kMarker).c_str(), "rb"))
        {
            char value[64]{};
            const size_t length = std::fread(value, 1, sizeof(value), file);
            std::fclose(file);
            return length == std::strlen(kVersion) && std::memcmp(value, kVersion, length) == 0;
        }
        return false;
    }
    inline std::string System(const std::string& shared, const char* system)
    {
        const std::string target = Sibling(shared, system), legacy = shared + "/" + system;
        return Activated(target) || !Present(legacy) ? target : legacy;
    }
    // The USB drive or extended storage a path is on ("/mnt/usb0" for "/mnt/usb0/homebrew/PPSA99360");
    // empty for any other place
    inline std::string DriveOf(const std::string& path)
    {
        for (const char* kind : {"/usb", "/ext"})
        {
            const std::string prefix = std::string(ECAM_DRIVES) + kind;
            size_t end = prefix.size();
            while (end < path.size() && path[end] >= '0' && path[end] <= '9')
                end++;
            if (path.compare(0, prefix.size(), prefix) == 0 && end > prefix.size() && (end == path.size() || path[end] == '/'))
                return path.substr(0, end);
        }
        return {};
    }
    // The folder the app was mounted from, by ShadowMountPlus's record, when it holds the app; empty
    // without one (an app mounted from an image has none)
    inline std::string MountSource(const char* record = ECAM_MOUNT_RECORD)
    {
        std::string path;
        if (FILE* file = std::fopen(record, "rb"))
        {
            char text[512]{};
            path.assign(text, std::fread(text, 1, sizeof(text) - 1, file));
            std::fclose(file);
        }
        while (!path.empty() && (path.back() == '\n' || path.back() == '\r' || path.back() == ' ' || path.back() == '\0' || path.back() == '/'))
            path.pop_back();
        struct stat info{};
        if (path.size() < 2 || path[0] != '/' || stat((path + "/eboot.bin").c_str(), &info) != 0 || !S_ISREG(info.st_mode))
            return {};
        return path;
    }
    // The launcher's data folder on the drive the app is mounted from, when it is there (the launcher
    // makes it on its first start there); empty for an app in /data or mounted from an image
    inline std::string DriveData(const char* record = ECAM_MOUNT_RECORD)
    {
        const std::string drive = DriveOf(MountSource(record));
        if (drive.empty()) return {};
        const std::string folder = drive + "/" + kDriveData;
        struct stat info{};
        return stat(folder.c_str(), &info) == 0 && S_ISDIR(info.st_mode) ? folder : std::string();
    }
    // Whether a folder holds anything but empty folders: a file, a link, or what cannot be read (not
    // taken for missing). The empty folders a start makes do not count.
    inline bool HoldsFiles(const std::string& path, int depth = 0)
    {
        struct stat info{};
        if (lstat(path.c_str(), &info) != 0) return errno != ENOENT && errno != ENOTDIR;
        if (!S_ISDIR(info.st_mode) || depth > 16) return true;
        DIR* folder = opendir(path.c_str());
        if (!folder) return true;
        bool holds = false;
        for (const dirent* entry; !holds && (entry = readdir(folder)) != nullptr;)
            if (std::strcmp(entry->d_name, ".") != 0 && std::strcmp(entry->d_name, "..") != 0)
                holds = HoldsFiles(path + "/" + entry->d_name, depth + 1);
        closedir(folder);
        return holds;
    }
    // The Switch's folder, which the launcher and Eden's own program choose alike: on the console
    // (System(shared, "eden")), unless the app's data is on the drive it is installed on (driveData,
    // DriveData's): then the eden folder beside it there, once activated, or while the console's holds
    // no files (it never had the Switch side's). Switch files already on the console stay in use.
    inline std::string Eden(const std::string& shared, const std::string& driveData)
    {
        const std::string console = System(shared, "eden");
        if (driveData.empty()) return console;
        const std::string drive = Sibling(driveData, "eden");
        return Activated(drive) || !HoldsFiles(console) ? drive : console;
    }
    // The folder made the active one: its marker, as a verified migration leaves
    inline bool Activate(const std::string& directory)
    {
        if (Activated(directory)) return true;
        if (mkdir(directory.c_str(), 0777) != 0 && errno != EEXIST) return false;
        FILE* file = std::fopen((directory + "/" + kMarker).c_str(), "wb");
        if (!file) return false;
        const bool written = std::fputs(kVersion, file) >= 0;
        return std::fclose(file) == 0 && written && Activated(directory);
    }
    inline std::string Cemu(const std::string& shared)
    {
        const std::string target = Sibling(shared, "cemu");
        if (Activated(target)) return target;
        for (const char* name : {"settings.xml", "mlc01", "keys.txt", "controllerProfiles", "graphicPacks", "reshade"})
            if (Present(shared + "/" + name)) return shared;
        // Also discover a nested Cemu layout if a previous development build created one.
        return Present(shared + "/cemu") ? shared + "/cemu" : target;
    }

    // 6.0's one folder (the launcher's app/folders.h): everything in the launcher's data folder, the games in
    // roms/, saves in saves/, mods in mods/, BIOS, keys and firmware in system/ (a folder for each console in
    // each), each emulator's own files in cores/ (a folder for each), and the launcher's in launcher/.
    // folders.txt at its top is there once an install has chosen it, a new one at its first start: it names
    // each part ("saves/wiiu") kept where it was ("at"), each rename the move made ("moved", from and to:
    // what a path saved before follows, and what Put back undoes), and where each moved part was ("was", what
    // Put back keeps it at). Every part not kept is in its place in the tree. Without it, an install from
    // before keeps its folders as they were (the functions above). The launcher writes it; the launcher and
    // Eden's program read it.
    inline constexpr const char* kFolders = "folders.txt";
    inline constexpr const char* kFoldersHeader = "playtendeux-folders 1";
    // The launcher's data folder for its data on the console (shared) or on the app's drive (driveData,
    // DriveData's), as the launcher's DecideRoot chooses it: the drive's once it is there
    inline std::string DataRoot(const std::string& shared, const std::string& driveData)
    {
        return driveData.empty() ? shared : driveData;
    }
    // A path as folders.txt holds it: under the data folder's parent (/data, a drive's top), relative to it,
    // so a drive that comes back as another usbN still has its own; else as it is
    inline std::string Relative(const std::string& root, const std::string& path)
    {
        const std::string parent = Parent(root);
        if (parent != "/" && path.size() > parent.size() + 1 && path.compare(0, parent.size(), parent) == 0 && path[parent.size()] == '/')
            return path.substr(parent.size() + 1);
        return path;
    }
    inline std::string Absolute(const std::string& root, const std::string& path)
    {
        return path.empty() || Full(path) ? path : Parent(root) + "/" + path;
    }
    struct Folders
    {
        bool decided = false; // folders.txt is there: every part is in the tree, but those it keeps
        std::string root;
        // at: a part and where it is kept; was: a moved part and where it was; moved: a folder or file renamed,
        // from where to where, in the order made
        std::vector<std::pair<std::string, std::string>> at, was, moved;
        std::string Of(const std::string& part) const
        {
            for (const auto& entry : at)
                if (entry.first == part) return entry.second;
            return root + "/" + part;
        }
        // Whether the part was kept where it was (or put elsewhere): Of names that place
        bool Kept(const std::string& part) const
        {
            for (const auto& entry : at)
                if (entry.first == part) return true;
            return false;
        }
        // A path saved before the move, where it is now: by the rename that took the folder or file holding it
        // (the deepest), as it is otherwise
        std::string Followed(const std::string& path) const
        {
            const std::pair<std::string, std::string>* best = nullptr;
            for (const auto& entry : moved)
            {
                const std::string& from = entry.first;
                const bool inside = path.compare(0, from.size(), from) == 0 && (path.size() == from.size() || path[from.size()] == '/');
                if (inside && (!best || from.size() > best->first.size())) best = &entry;
            }
            return best ? best->second + path.substr(best->first.size()) : path;
        }
    };
    // folders.txt's lines after its header: "at", "was", "moved", a tab, then two: the part (or the folder
    // moved from), a tab, the folder (or where it was moved to)
    inline Folders ReadFolders(const std::string& root)
    {
        Folders folders;
        folders.root = root;
        FILE* file = std::fopen((root + "/" + kFolders).c_str(), "rb");
        if (!file) return folders;
        char line[4352];
        bool first = true;
        while (std::fgets(line, sizeof(line), file))
        {
            std::string text = line;
            while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
            if (first)
            {
                first = false;
                if (text != kFoldersHeader) break;
                folders.decided = true;
                continue;
            }
            const size_t tab = text.find('\t'), second = tab == std::string::npos ? tab : text.find('\t', tab + 1);
            if (second == std::string::npos || second == tab + 1 || second + 1 >= text.size()) continue;
            const std::string kind = text.substr(0, tab), first = text.substr(tab + 1, second - tab - 1);
            const std::string path = Absolute(root, text.substr(second + 1));
            if (kind == "at") folders.at.emplace_back(first, path);
            else if (kind == "was") folders.was.emplace_back(first, path);
            else if (kind == "moved") folders.moved.emplace_back(Absolute(root, first), path);
        }
        std::fclose(file);
        return folders;
    }
    // The Switch side's game files (Eden's game files folder's keys/, firmware/, roms/, updates/, dlc/, mods/,
    // cheats/) in the one folder, for a child of that folder ("keys/prod.keys"): the keys and firmware in
    // system/switch, the games, updates and DLC in roms/switch, the mods and cheats in mods/switch. Empty for
    // another child, which stays in Eden's own folder (cores/eden)
    inline std::string SwitchFiles(const Folders& folders, const std::string& child)
    {
        const size_t slash = child.find('/');
        const std::string first = child.substr(0, slash), rest = slash == std::string::npos ? std::string() : child.substr(slash);
        if (first == "keys" || first == "firmware") return folders.Of("system/switch") + "/" + first + rest;
        if (first == "roms") return folders.Of("roms/switch") + rest;
        if (first == "updates" || first == "dlc") return folders.Of("roms/switch/" + first) + rest;
        if (first == "mods") return folders.Of("mods/switch") + rest;
        if (first == "cheats") return folders.Of("mods/switch/cheats") + rest;
        return {};
    }
    // The same of the Switch 2 (Lichii's), where its files are parts of the one folder too: the PC app's
    inline std::string Switch2Files(const Folders& folders, const std::string& child)
    {
        const size_t slash = child.find('/');
        const std::string first = child.substr(0, slash), rest = slash == std::string::npos ? std::string() : child.substr(slash);
        if (first == "keys" || first == "firmware") return folders.Of("system/switch2") + "/" + first + rest;
        if (first == "roms") return folders.Of("roms/switch2") + rest;
        if (first == "updates" || first == "dlc") return folders.Of("roms/switch2/" + first) + rest;
        if (first == "saves") return folders.Of("saves/switch2") + rest;
        if (first == "mods") return folders.Of("mods/switch2") + rest;
        if (first == "cheats") return folders.Of("mods/switch2/cheats") + rest;
        return {};
    }
    // Eden's covers (the games' icons and names it has read) and logs: in Eden's own folder (eden) before an install
    // has chosen, or while folders.txt keeps it where it was; in the one folder, with the launcher's
    // (launcher/covers/switch, launcher/logs/eden)
    inline std::string EdenCovers(const Folders& folders, const std::string& eden)
    {
        return !folders.decided || folders.Kept("cores/eden") ? eden + "/covers" : folders.Of("launcher") + "/covers/switch";
    }
    inline std::string EdenLogs(const Folders& folders, const std::string& eden)
    {
        return !folders.decided || folders.Kept("cores/eden") ? eden + "/logs" : folders.Of("launcher") + "/logs/eden";
    }
}

#endif
