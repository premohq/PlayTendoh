// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: what the launcher asks of the parts not ported yet (docs/DESKTOP.md's
// checklist), answered as an app without them: no update, no network shares, no remote screen, no home screen
// tiles. Each goes from here as its part is ported; none makes anything up.
#include "../../port/app/esde_get.h"
#include "../../port/app/forwarders.h"
#include "../../port/app/lang.h"
#include "../../port/app/netfs.h"
#include "../../port/app/paths.h"
#include "../../port/app/updates.h"
#include "../../port/eden/eden.h"
#include "../../port/eden/rooms.h"
#include "../../port/esde/esde.h"
#include "../../port/frontend/settings.h"
#include "../../port/stream/stream.h"

#include <fstream>

// -- downloads: none yet of the app's update and ES-DE -----------------------------------------------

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

// -- the console's own: home screen tiles ------------------------------------------------------------

namespace ps5forwarders
{
	void Start(const Request&) {}
	bool HasTile(const std::string&) { return false; }
	void StartRemove(const Request&) {}
	Status GetStatus() { return {}; }
	void Stop() {}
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

// -- Eden's rooms, which its library does not join yet ---

namespace ps5rooms
{
	void Refresh() {}
	bool Asked() { return true; }
	Status Get() { return {false, false, {}, {}}; }
	bool ValidNickname(const std::string& name) { return name.size() >= 4 && name.size() <= 20; }
}
