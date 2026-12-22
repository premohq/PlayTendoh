// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: names the console's libSceCommonDialog for the link (tools/link.sh), which the SDK has no
// import library for: the one call the PS5's keyboard needs before it opens, asked for by Eden as a core
// file (port/ps5/core_imports.txt) for a Switch game's text. As ProsperoEden's own
// tools/stubs/libSceCommonDialog.c; nothing here goes into the app or runs.
int sceCommonDialogInitialize(void)
{
	return -1;
}
