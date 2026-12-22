// SPDX-License-Identifier: GPL-3.0-or-later
// A home screen tile's param.json asks the PS5 for no download data (app/tile_param.h): psfwd's own text
// (the PS5 Forwarder Format's src/psfwd.c writes "downloadDataSize": 256) made 0 with nothing else changed,
// and a param.json already at 0, without the key, with another spacing or a value that is not a number,
// left alone.
#include "app/tile_param.h"
#include <iostream>
#include <stdexcept>
#include <string>

static void Check(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
    std::cout << "PASS  " << what << '\n';
}

int main() {
    // as psfwd_param_json writes it
    const std::string psfwd = "{\n  \"contentBadgeType\": 1,\n  \"contentId\": \"UP9000-PPSA99361_00-PS5FORWARDER0000\",\n"
                              "  \"contentVersion\": \"01.000.000\",\n  \"downloadDataSize\": 256,\n  \"gameIntent\": {}\n}\n";
    std::string json = psfwd;
    Check(ps5tiles::WithoutDownloadData(json), "psfwd's param.json: changed");
    Check(json == "{\n  \"contentBadgeType\": 1,\n  \"contentId\": \"UP9000-PPSA99361_00-PS5FORWARDER0000\",\n"
                  "  \"contentVersion\": \"01.000.000\",\n  \"downloadDataSize\": 0,\n  \"gameIntent\": {}\n}\n",
          "its downloadDataSize 0, and nothing else changed");
    Check(!ps5tiles::WithoutDownloadData(json), "a param.json at 0 already: left alone (a second start changes nothing)");

    std::string tight = "{\"downloadDataSize\":1024,\"x\":1}";
    Check(ps5tiles::WithoutDownloadData(tight) && tight == "{\"downloadDataSize\":0,\"x\":1}", "without spaces: 1024 made 0");

    std::string none = "{\"contentVersion\": \"01.000.000\"}", odd = "{\"downloadDataSize\": \"256\"}", zeros = "{\"downloadDataSize\": 000}";
    const std::string none0 = none, odd0 = odd, zeros0 = zeros;
    Check(!ps5tiles::WithoutDownloadData(none) && none == none0, "no downloadDataSize: left alone");
    Check(!ps5tiles::WithoutDownloadData(odd) && odd == odd0, "a value that is not a number: left alone");
    Check(!ps5tiles::WithoutDownloadData(zeros) && zeros == zeros0, "000 is 0: left alone");
    std::cout << "tile param: all passed\n";
    return 0;
}
