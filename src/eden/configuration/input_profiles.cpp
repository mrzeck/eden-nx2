// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

// SPDX-License-Identifier: GPL-2.0-or-later

#include <system_error>

#include <fmt/ranges.h>

#include "common/fs/fs.h"
#include "common/fs/fs_paths.h"
#include "common/fs/path_util.h"
#include "common/logging.h"
#include "frontend_common/config.h"
#include "eden/configuration/input_profiles.h"

namespace FS = Common::FS;

namespace {

bool ProfileExistsInFilesystem(std::string_view profile_name) {
    return FS::Exists(FS::GetEdenPath(FS::EdenPath::ConfigDir) / "input" /
                      fmt::format("{}.ini", profile_name));
}

bool IsINI(const std::filesystem::path& filename) {
    return filename.extension() == ".ini";
}

std::filesystem::path GetNameWithoutExtension(std::filesystem::path filename) {
    return filename.replace_extension();
}

std::filesystem::path GetLegacyEdenInputProfileDir() {
#ifdef _WIN32
    return FS::GetAppDataRoamingDirectory() / EDEN_LEGACY_DIR / CONFIG_DIR / "input";
#elif !defined(__ANDROID__)
    return FS::GetDataDirectory("XDG_CONFIG_HOME") / EDEN_LEGACY_DIR / "input";
#else
    return {};
#endif
}

void ImportLegacyEdenProfiles(const std::filesystem::path& input_profile_loc) {
    const auto legacy_input_loc = GetLegacyEdenInputProfileDir();
    if (legacy_input_loc.empty() || legacy_input_loc == input_profile_loc ||
        !FS::IsDir(legacy_input_loc)) {
        return;
    }

    FS::IterateDirEntries(
        legacy_input_loc,
        [&input_profile_loc](const std::filesystem::path& full_path) {
            const auto filename = full_path.filename();
            const auto name_without_ext =
                Common::FS::PathToUTF8String(GetNameWithoutExtension(filename));
            if (!IsINI(filename) || !InputProfiles::IsProfileNameValid(name_without_ext)) {
                return true;
            }

            const auto dest_path = input_profile_loc / filename;
            if (FS::Exists(dest_path)) {
                return true;
            }

            if (!FS::IsDir(input_profile_loc) && !FS::CreateDirs(input_profile_loc)) {
                LOG_WARNING(Config, "Failed to create input profile directory `{}`",
                            Common::FS::PathToUTF8String(input_profile_loc));
                return false;
            }

            std::error_code ec;
            if (std::filesystem::copy_file(full_path, dest_path,
                                           std::filesystem::copy_options::skip_existing, ec)) {
                LOG_INFO(Config, "Imported input profile `{}` from Eden", name_without_ext);
            } else if (ec) {
                LOG_WARNING(Config, "Failed to import input profile `{}`: {}", name_without_ext,
                            ec.message());
            }
            return true;
        },
        FS::DirEntryFilter::File);
}

} // namespace

InputProfiles::InputProfiles() {
    const auto input_profile_loc = FS::GetEdenPath(FS::EdenPath::ConfigDir) / "input";
    ImportLegacyEdenProfiles(input_profile_loc);

    if (!FS::IsDir(input_profile_loc)) {
        return;
    }

    FS::IterateDirEntries(
        input_profile_loc,
        [this](const std::filesystem::path& full_path) {
            const auto filename = full_path.filename();
            const auto name_without_ext =
                Common::FS::PathToUTF8String(GetNameWithoutExtension(filename));

            if (IsINI(filename) && IsProfileNameValid(name_without_ext)) {
                map_profiles.insert_or_assign(
                    name_without_ext,
                    std::make_unique<QtConfig>(name_without_ext, Config::ConfigType::InputProfile));
            }

            return true;
        },
        FS::DirEntryFilter::File);
}

InputProfiles::~InputProfiles() = default;

std::vector<std::string> InputProfiles::GetInputProfileNames() {
    std::vector<std::string> profile_names;
    profile_names.reserve(map_profiles.size());

    auto it = map_profiles.cbegin();
    while (it != map_profiles.cend()) {
        const auto& [profile_name, config] = *it;
        if (!ProfileExistsInFilesystem(profile_name)) {
            it = map_profiles.erase(it);
            continue;
        }

        profile_names.push_back(profile_name);
        ++it;
    }

    std::stable_sort(profile_names.begin(), profile_names.end());

    return profile_names;
}

bool InputProfiles::IsProfileNameValid(std::string_view profile_name) {
    return profile_name.find_first_of("<>:;\"/\\|,.!?*") == std::string::npos;
}

bool InputProfiles::CreateProfile(const std::string& profile_name, std::size_t player_index) {
    if (ProfileExistsInMap(profile_name)) {
        return false;
    }

    map_profiles.insert_or_assign(
        profile_name, std::make_unique<QtConfig>(profile_name, Config::ConfigType::InputProfile));

    return SaveProfile(profile_name, player_index);
}

bool InputProfiles::DeleteProfile(const std::string& profile_name) {
    if (!ProfileExistsInMap(profile_name)) {
        return false;
    }

    if (!ProfileExistsInFilesystem(profile_name) ||
        FS::RemoveFile(map_profiles[profile_name]->GetConfigFilePath())) {
        map_profiles.erase(profile_name);
    }

    return !ProfileExistsInMap(profile_name) && !ProfileExistsInFilesystem(profile_name);
}

bool InputProfiles::LoadProfile(const std::string& profile_name, std::size_t player_index) {
    if (!ProfileExistsInMap(profile_name)) {
        return false;
    }

    if (!ProfileExistsInFilesystem(profile_name)) {
        map_profiles.erase(profile_name);
        return false;
    }

    LOG_INFO(Config, "Loading input profile `{}`", profile_name);

    map_profiles[profile_name]->ReadQtControlPlayerValues(player_index);
    return true;
}

bool InputProfiles::SaveProfile(const std::string& profile_name, std::size_t player_index) {
    if (!ProfileExistsInMap(profile_name)) {
        return false;
    }

    map_profiles[profile_name]->SaveQtControlPlayerValues(player_index);
    return true;
}

bool InputProfiles::ProfileExistsInMap(const std::string& profile_name) const {
    return map_profiles.find(profile_name) != map_profiles.end();
}
