// SPDX-FileCopyrightText: 2026 Jean-Cyril Poiraud <jclgms@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later
// Verification opt-in des mises a jour via l'API GitHub Releases (WinHTTP).
#pragma once
#include <windows.h>
#include <string>

enum class UpdateError { None, InvalidArguments, Network, Http, InvalidResponse };

bool CheckForUpdate(const wchar_t* appName, const wchar_t* repo,
                    std::wstring& latestVersion, UpdateError& error,
                    DWORD& httpStatus);
bool IsNewerVersion(const std::wstring& candidate, const std::wstring& current);
bool ExtractReleaseTag(const std::string& body, std::wstring& version);
