// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: the network as the shared downloads ask for it (port/ps5/net.h, port/ps5/curl_socket.h). A
// PC finds hosts itself, so curl is left to; and an HTTPS server is checked against the system's certificates.
#include "../../port/ps5/net.h"
#include "../../port/ps5/curl_socket.h"
#include "../../port/ps5/log.h"

#include <cstring>
#include <filesystem>
#ifndef _WIN32
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#else
#include <ws2tcpip.h>
#endif

namespace ps5net
{
	uint32_t Resolve(const std::string& host)
	{
#ifdef _WIN32
		static const int started = [] { WSADATA data; return WSAStartup(MAKEWORD(2, 2), &data); }(); // asked before curl has
		(void)started;
#endif
		addrinfo hints{}, *found = nullptr;
		hints.ai_family = AF_INET;
		hints.ai_socktype = SOCK_STREAM;
		if (getaddrinfo(host.c_str(), nullptr, &hints, &found) != 0 || !found)
		{
			ps5log::Line("[net] {} could not be found", host);
			return 0;
		}
		sockaddr_in address{};
		std::memcpy(&address, found->ai_addr, sizeof(address));
		freeaddrinfo(found);
		return address.sin_addr.s_addr;
	}

	// curl finds them itself, and says so when it cannot: the list only has to be one, as a console's with no address
	// in it is a host not found. Its entry takes a host out of curl's cache, where it is not yet
	curl_slist* AddResolve(curl_slist* list, const std::string& host, int port)
	{
		return curl_slist_append(list, ("-" + host + ":" + std::to_string(port)).c_str());
	}
	curl_slist* AddResolve(curl_slist* list, const std::string& host, int port, std::initializer_list<const char*>) { return AddResolve(list, host, port); }
}

namespace ps5curl
{
	void Trust(CURL* curl)
	{
#ifdef _WIN32
		curl_easy_setopt(curl, CURLOPT_SSL_OPTIONS, (long)CURLSSLOPT_NATIVE_CA); // Windows' own store
#else
		// where this Linux keeps them: a program made on one distribution runs on another
		static const std::string file = [] {
			for (const char* path : {"/etc/ssl/certs/ca-certificates.crt", "/etc/pki/tls/certs/ca-bundle.crt", "/etc/ssl/ca-bundle.pem", "/etc/ssl/cert.pem"})
				if (std::error_code ec; std::filesystem::exists(path, ec))
					return std::string(path);
			return std::string();
		}();
		if (!file.empty())
			curl_easy_setopt(curl, CURLOPT_CAINFO, file.c_str());
#endif
	}
}
