/*!
 * @brief lib ディレクトリの確認のテスト
 * @details ディレクトリは作らない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/main-win-lib-directory.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <string>

TEST_CASE("Lib directory root is required")
{
    const auto requirement = LibDirectoryPlan::lib_directory();
    CHECK_EQ(static_cast<int>(requirement.directory), static_cast<int>(LibDirectory::Lib));
    CHECK_UNARY(requirement.vital);
}

TEST_CASE("Lib subdirectories keep required flags when edit exists")
{
    const LibDirectoryPlan plan(true);
    const std::array<DirectoryRequirement, 10> expected{ {
        { LibDirectory::Apex, false },
        { LibDirectory::Bone, false },
        { LibDirectory::Data, false },
        { LibDirectory::File, true },
        { LibDirectory::Help, false },
        { LibDirectory::Info, false },
        { LibDirectory::Pref, true },
        { LibDirectory::Save, false },
        { LibDirectory::User, true },
        { LibDirectory::Xtra, true },
    } };
    const auto requirements = plan.subdirectories();
    for (size_t index = 0; index < expected.size(); ++index) {
        CHECK_EQ(static_cast<int>(requirements[index].directory), static_cast<int>(expected[index].directory));
        CHECK_EQ(requirements[index].vital, expected[index].vital);
    }
}

TEST_CASE("Lib data directory is required when edit is missing")
{
    const LibDirectoryPlan plan(false);
    const std::array<DirectoryRequirement, 10> expected{ {
        { LibDirectory::Apex, false },
        { LibDirectory::Bone, false },
        { LibDirectory::Data, true },
        { LibDirectory::File, true },
        { LibDirectory::Help, false },
        { LibDirectory::Info, false },
        { LibDirectory::Pref, true },
        { LibDirectory::Save, false },
        { LibDirectory::User, true },
        { LibDirectory::Xtra, true },
    } };
    const auto requirements = plan.subdirectories();
    for (size_t index = 0; index < expected.size(); ++index) {
        CHECK_EQ(static_cast<int>(requirements[index].directory), static_cast<int>(expected[index].directory));
        CHECK_EQ(requirements[index].vital, expected[index].vital);
    }
}

TEST_CASE("Lib news file follows the language")
{
#ifdef JP
    CHECK_EQ(std::string(LibDirectoryPlan::news_file_name()), std::string("news_j.txt"));
#else
    CHECK_EQ(std::string(LibDirectoryPlan::news_file_name()), std::string("news.txt"));
#endif
}

TEST_CASE("Lib xtra directories name graf sound and music")
{
    const LibDirectoryPlan plan(true);
    const auto xtra_directories = plan.xtra_directories();
    CHECK_EQ(static_cast<int>(xtra_directories[0].directory), static_cast<int>(LibDirectory::Graf));
    CHECK_EQ(std::string(xtra_directories[0].name), std::string("graf"));
    CHECK_UNARY(xtra_directories[0].vital);
    CHECK_EQ(static_cast<int>(xtra_directories[1].directory), static_cast<int>(LibDirectory::Sound));
    CHECK_EQ(std::string(xtra_directories[1].name), std::string("sound"));
    CHECK_UNARY_FALSE(xtra_directories[1].vital);
    CHECK_EQ(static_cast<int>(xtra_directories[2].directory), static_cast<int>(LibDirectory::Music));
    CHECK_EQ(std::string(xtra_directories[2].name), std::string("music"));
    CHECK_UNARY_FALSE(xtra_directories[2].vital);
}

TEST_CASE("Lib missing directory stays when it exists")
{
    const MissingDirectory required(true, true);
    const MissingDirectory optional(true, false);
    CHECK_EQ(static_cast<int>(required.action()), static_cast<int>(MissingDirectoryAction::Keep));
    CHECK_EQ(static_cast<int>(optional.action()), static_cast<int>(MissingDirectoryAction::Keep));
}

TEST_CASE("Lib missing required directory is not created")
{
    const MissingDirectory missing(false, true);
    CHECK_EQ(static_cast<int>(missing.action()), static_cast<int>(MissingDirectoryAction::QuitMissing));
}

TEST_CASE("Lib missing optional directory is created")
{
    const MissingDirectory missing(false, false);
    CHECK_EQ(static_cast<int>(missing.action()), static_cast<int>(MissingDirectoryAction::Create));
}

#endif
