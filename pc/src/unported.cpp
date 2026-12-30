// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: what the launcher asks of the parts not ported yet (docs/DESKTOP.md's
// checklist), answered as an app without them: no Wii U games (Cemu) nor its packs, no update, no network
// shares, no remote screen, no home screen tiles. Each goes from here as its part is ported; none makes anything up.
#include "../../port/app/emulator.h"
#include "../../port/app/esde_get.h"
#include "../../port/app/forwarders.h"
#include "../../port/app/lang.h"
#include "../../port/app/mods.h"
#include "../../port/app/netfs.h"
#include "../../port/app/pack_updates.h"
#include "../../port/app/paths.h"
#include "../../port/app/updates.h"
#include "../../port/app/usb_devices.h"
#include "../../port/eden/eden.h"
#include "../../port/eden/rooms.h"
#include "../../port/eglantine/launch.h"
#include "../../port/esde/esde.h"
#include "../../port/frontend/settings.h"
#include "../../port/stream/stream.h"

#include <fstream>

// -- downloads: none yet of Cemu's graphic packs, the app's update and ES-DE -------------------------

namespace ps5packs
{
	std::string InstalledVersion() { return {}; }
	bool Newer(const std::string&, const std::string&) { return false; }
	void Start() {}
	Status GetStatus() { return {}; }
	void Stop() {}
}

namespace ps5update
{
	void Start() {}
	void Check() {}
	void Install() {}
	Status GetStatus() { return {}; }
	bool Prompting() { return false; }
	void Dismiss() {}
	void Restart() {}
	bool Cancel() { return false; }
	void Stop() {}
	std::string PreviousVersion() { return {}; }
	bool GoBack(std::string& error)
	{
		error = ps5lang::Tr("No earlier version is kept here.");
		return false;
	}
}

namespace ps5esdeget
{
	void Start() {}
	Status GetStatus() { return {}; }
	bool Busy() { return false; }
	bool Cancel() { return false; }
	bool Remove(std::string&) { return true; }
}

namespace ps5esde
{
	bool Available() { return false; }
	void BackToFrontend(const ps5settings::Launcher&, const std::string&) {}
}

// -- the console's own: home screen tiles, mods from its drives, Cemu's USB devices -----------------

namespace ps5mods
{
	std::vector<std::string> Folders(const std::vector<std::string>&) { return {}; }
	void Start(const std::vector<std::string>&, uint64_t, const std::string&) {}
	Status GetStatus() { return {}; }
	void Stop() {}
	std::string Folder() { return {}; }
}

namespace ps5forwarders
{
	void Start(const Request&) {}
	bool HasTile(const std::string&) { return false; }
	void StartRemove(const Request&) {}
	Status GetStatus() { return {}; }
	void Stop() {}
}

namespace ps5usb
{
	const char* Name(Device device)
	{
		return device == Device::Skylanders ? "Skylanders Portal of Power" : device == Device::Infinity ? "Disney Infinity Base" : "LEGO Dimensions Toypad";
	}
	std::string Folder(Device device)
	{
		return ps5paths::Root() + "/figures/" + (device == Device::Skylanders ? "skylanders" : device == Device::Infinity ? "infinity" : "dimensions");
	}
	bool Enabled(Device) { return false; }
	void SetEnabled(Device, bool) {}
	bool Plugged(Device) { return false; }
	std::vector<std::string> Figures(Device) { return {}; }
	std::vector<Slot> Slots(Device) { return {}; }
	void RequestFigure(Device, size_t, const std::string&) {}
	void Refresh() {}
	void GameStarted() {}
	void ServiceRequests() {}
	std::string LastError() { return {}; }
}

// -- Cemu (the Wii U side): not on the desktop yet, so no games and no Cemu settings beyond the defaults

namespace ps5emu
{
	namespace
	{
		CemuSettings& Kept()
		{
			static CemuSettings settings;
			return settings;
		}
		std::array<PlayerControls, 4> s_players{};
	}
	bool Scanning() { return false; }
	void ApplyOptions(const Options&) {}
	CemuSettings GetCemuSettings() { return Kept(); }
	void SetCemuSettings(const CemuSettings& settings) { Kept() = settings; }
	int OverlayCorner() { return 0; }
	void StartCore(const Options&) {}
	bool CoreStarted(bool& ok, std::string& error)
	{
		ok = false;
		error = ps5lang::Tr("The Wii U side is not in this copy of Playtendeux yet.");
		return true;
	}
	void FinishCoreStart() {}
	bool ExitAfterGame() { return false; }
	bool KeptGameList() { return false; }
	void LogMemory() {}
	void Rescan() {}
	std::string CoverPath(uint64_t) { return {}; }
	std::string CoverFile(uint64_t, bool) { return {}; }
	std::string BootScreenPath(uint64_t) { return {}; }
	std::vector<Game> ListGames() { return {}; }
	std::vector<GraphicPackInfo> ListGraphicPacks(uint64_t) { return {}; }
	int EnabledGraphicPackCount(uint64_t) { return 0; }
	bool ToggleGraphicPack(uint64_t, size_t) { return false; }
	void SetGraphicPackPreset(uint64_t, size_t, const std::string&, const std::string&) {}
	PlayerControls GetPlayerControls(int player) { return s_players[player & 3]; }
	void SetEmulatedType(int player, EmulatedType type) { s_players[player & 3].type = type; }
	void SetMotion(int player, bool enabled) { s_players[player & 3].motion = enabled; }
	void SetRumble(int player, int percent) { s_players[player & 3].rumble = percent; }
	void SetDeadzones(int player, int left, int right) { s_players[player & 3].leftDeadzone = left, s_players[player & 3].rightDeadzone = right; }
	void ResetControls(int) {}
	std::vector<ButtonMapping> ListMappings(int) { return {}; }
	void SetMapping(int, size_t, PadInput) {}
	FaceLayout GetFaceLayout(int) { return FaceLayout::None; }
	void SetFaceLayout(int, FaceLayout) {}
	void ApplyTouchpadClick(int, int, bool) {}
	int TouchpadClick(int) { return 0; }
	void ClearMapping(int, size_t) {}
	InstallCandidate InspectInstall(const std::string&)
	{
		InstallCandidate candidate;
		candidate.note = ps5lang::Tr("The Wii U side is not in this copy of Playtendeux yet.");
		return candidate;
	}
	bool StartInstall(const std::string&, std::string& error)
	{
		error = ps5lang::Tr("The Wii U side is not in this copy of Playtendeux yet.");
		return false;
	}
	InstallStatus GetInstallStatus() { return {}; }
	void CancelInstall() {}
	void InstalledAddOns(uint64_t, bool& update, bool& dlc) { update = dlc = false; }
	bool RemoveInstalled(uint64_t, bool, bool, std::string&) { return false; }
	void ReloadGraphicPacks() {}
	std::vector<WiiuAccount> ListAccounts() { return {}; }
	void ReloadAccounts() {}
	void LoadExecApp(const std::string&, const std::vector<std::string>&, bool, const std::string&) {}
	void RestartToLibrary() {}
	uint32_t CurrentAccount() { return 0; }
	void SetCurrentAccount(uint32_t) {}
	uint32_t CreateAccount(const std::string&, std::string& error)
	{
		error = ps5lang::Tr("The Wii U side is not in this copy of Playtendeux yet.");
		return 0;
	}
	bool RenameAccount(uint32_t, const std::string&) { return false; }
	bool DeleteAccount(uint32_t, std::string&) { return false; }
	uint32_t AccountForUser(const std::string&, const std::string&, std::map<std::string, std::string>&) { return 0; }
	void StartFindingInstallables(const std::vector<FindRoot>&) {}
	bool FindingInstallables(std::string*) { return false; }
	std::vector<Installable> FoundInstallables() { return {}; }
	void RefreshInstalledVersions(std::vector<Installable>&) {}
	void StopFindingInstallables() {}
}

// -- the network's: the remote touch screen, shares -------------------------------------------------

namespace ps5stream
{
	void Configure(bool) {}
	bool Enabled() { return false; }
	State Current() { return {}; }
	const char* Describe(State::Kind kind)
	{
		switch (kind)
		{
		case State::Kind::Off: return "Off";
		case State::Kind::Waiting: return "Waiting for a browser";
		case State::Kind::Showing: return "A browser is showing it";
		case State::Kind::NoNetwork: return "No network";
		case State::Kind::NoPort: return "No free port for the server";
		}
		return "";
	}
}

namespace ps5netfs
{
	const char* const kRoot = "/net";
	static std::vector<Share> s_shares;
	bool is_net(std::string_view path) { return path.rfind("/net/", 0) == 0 || path == "/net"; }
	void set_shares(const std::vector<Share>& shares) { s_shares = shares; }
	std::vector<Share> shares() { return s_shares; }
	std::string root_of(const Share& share) { return "/net/" + share.name; }
	std::string unique_name(const Share& share, const std::vector<Share>&) { return share.share.empty() ? share.host : share.share + " on " + share.host; }
	bool load(const std::string&, std::vector<Share>& out)
	{
		out.clear();
		return true;
	}
	bool save(const std::string&, const std::vector<Share>&) { return true; }
	Problem test(const Share&, std::string*) { return Problem::NoComputer; }
	Problem enumerate(const Share&, std::vector<std::string>& out, std::string*)
	{
		out.clear();
		return Problem::NoComputer;
	}
	std::vector<Found> discover() { return {}; }
	bool list(const std::string&, std::vector<Entry>& out)
	{
		out.clear();
		return false;
	}
}

// -- the programs the console starts beside the app: Eden, Lichii (Switch 2), Porpoise X, ES-DE -----

namespace ps5eden
{
	void WriteSession(const Session&) {}
	std::string Nickname(const ps5settings::N3ds& nx) { return nx.nxNickname.empty() ? std::string("Player") : nx.nxNickname; }
}

namespace ps5rooms
{
	void Refresh() {}
	bool Asked() { return true; }
	Status Get() { return {false, false, {}, {}}; }
	bool ValidNickname(const std::string& name) { return name.size() >= 4 && name.size() <= 20; }
}

namespace ps5eglantine
{
	bool KeysFound() { return false; }
	bool FirmwareFound() { return false; }
	std::string DataFolder() { return ps5paths::ConsoleRoot() + "/lichii"; }
	std::string ClearShaderCache(uint64_t) { return {}; }
}
