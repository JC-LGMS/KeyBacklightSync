#pragma once
#include <string>

bool CheckForUpdate(std::wstring& latestVersion, std::wstring& error);
bool IsNewerVersion(const std::wstring& candidate, const std::wstring& current);
bool ExtractReleaseTag(const std::string& body, std::wstring& version);
