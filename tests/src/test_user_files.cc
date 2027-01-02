//
//   Copyright 2026 Metehan Gezer
//
//    Licensed under the Apache License, Version 2.0 (the "License");
//    you may not use this file except in compliance with the License.
//    You may obtain a copy of the License at
//
//        http://www.apache.org/licenses/LICENSE-2.0
//

#include <filesystem>
#include <fstream>

#include "game/w_game_info.h"
#include "util/w_dialogs.h"
#include "util/w_vfs.h"
#include "w_test.h"

using namespace wiesel;

namespace {

// A file system with user:// on a fresh temp directory and app:// next to it,
// never the real user directory.
struct UserFiles {
  explicit UserFiles(const char* name) {
    root = std::filesystem::temp_directory_path() / "wiesel_user_files" / name;
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root / "user");
    std::filesystem::create_directories(root / "app");
    vfs.Mount(VirtualFileSystem::kUserMount, root / "user");
    vfs.Mount("app://", root / "app");
  }

  ~UserFiles() { std::filesystem::remove_all(root); }

  std::string Read(const std::string& path) {
    std::vector<char> chars = vfs.Open(path).AsChars();
    return {chars.begin(), chars.end()};
  }

  std::filesystem::path root;
  VirtualFileSystem vfs;
};

}  // namespace

WIESEL_TEST(UserFileIsWrittenAndReadBack) {
  UserFiles files("write");
  EXPECT_TRUE(!files.vfs.FileExists("user://save.txt"));
  EXPECT_TRUE(files.vfs.WriteUserFile("user://save.txt", "12 3 4 1"));
  EXPECT_TRUE(files.vfs.FileExists("user://save.txt"));
  EXPECT_TRUE(files.Read("user://save.txt") == "12 3 4 1");

  // Folders are made on the way.
  EXPECT_TRUE(files.vfs.WriteUserFile("user://slots/a/run.json", "{}"));
  EXPECT_TRUE(files.Read("user://slots/a/run.json") == "{}");
}

WIESEL_TEST(UserFileOverwriteLeavesNoTempFile) {
  UserFiles files("overwrite");
  EXPECT_TRUE(files.vfs.WriteUserFile("user://save.txt", "old and longer"));
  EXPECT_TRUE(files.vfs.WriteUserFile("user://save.txt", "new"));
  EXPECT_TRUE(files.Read("user://save.txt") == "new");

  int count = 0;
  for (const auto& entry :
       std::filesystem::directory_iterator(files.root / "user")) {
    (void)entry;
    count++;
  }
  EXPECT_TRUE(count == 1);
}

WIESEL_TEST(GameCannotWriteOutsideItsDirectory) {
  UserFiles files("outside");
  EXPECT_TRUE(!files.vfs.WriteUserFile("app://scene.wscene", "x"));
  EXPECT_TRUE(!files.vfs.WriteUserFile("user://../app/scene.wscene", "x"));
  EXPECT_TRUE(!files.vfs.WriteUserFile("user://a/../../app/scene.wscene", "x"));
  EXPECT_TRUE(!files.vfs.WriteUserFile("user://a\\..\\..\\app\\x", "x"));
  EXPECT_TRUE(!files.vfs.WriteUserFile("user://", "x"));
  EXPECT_TRUE(!files.vfs.WriteUserFile("/etc/passwd", "x"));
  EXPECT_TRUE(std::filesystem::is_empty(files.root / "app"));
  EXPECT_TRUE(std::filesystem::is_empty(files.root / "user"));

  // A name that merely contains dots is fine.
  EXPECT_TRUE(files.vfs.WriteUserFile("user://run..bak", "x"));
}

WIESEL_TEST(GameCannotDeleteOutsideItsDirectory) {
  UserFiles files("delete");
  std::ofstream(files.root / "app" / "keep.txt") << "keep";
  EXPECT_TRUE(files.vfs.WriteUserFile("user://save.txt", "x"));

  EXPECT_TRUE(!files.vfs.DeleteUserFile("app://keep.txt"));
  EXPECT_TRUE(!files.vfs.DeleteUserFile("user://../app/keep.txt"));
  EXPECT_TRUE(std::filesystem::exists(files.root / "app" / "keep.txt"));

  EXPECT_TRUE(files.vfs.DeleteUserFile("user://save.txt"));
  EXPECT_TRUE(!files.vfs.FileExists("user://save.txt"));
  EXPECT_TRUE(!files.vfs.DeleteUserFile("user://save.txt"));
}

WIESEL_TEST(WritingWithoutAUserDirectoryFails) {
  VirtualFileSystem vfs;
  EXPECT_TRUE(!vfs.WriteUserFile("user://save.txt", "x"));
}

WIESEL_TEST(GameNameBecomesOneDirectoryName) {
  GameInfo info;
  info.name = "Undertow";
  EXPECT_TRUE(info.DataDirectoryName() == "Undertow");
  info.name = "My Game: Part 2";
  EXPECT_TRUE(info.DataDirectoryName() == "My Game_ Part 2");
  info.name = "../../etc";
  EXPECT_TRUE(info.DataDirectoryName() == "_.._etc");
  info.name = "..";
  EXPECT_TRUE(info.DataDirectoryName() == "Game");
  info.name = "";
  EXPECT_TRUE(info.DataDirectoryName() == "Game");
  info.name = " trailing. ";
  EXPECT_TRUE(info.DataDirectoryName() == "trailing");
}

WIESEL_TEST(ARenamedGameKeepsTheFilesOfItsPlayer) {
  namespace fs = std::filesystem;
  const fs::path base = fs::temp_directory_path() / "wiesel_renamed_game";
  fs::remove_all(base);
  const auto write = [&base](const std::string& game, const std::string& text) {
    fs::create_directories(base / game / "user");
    std::ofstream(base / game / "user" / "save.txt") << text;
  };
  const auto read = [](const fs::path& directory) {
    std::string text;
    std::ifstream(directory / "save.txt") >> text;
    return text;
  };
  GameInfo info;
  info.name = "New: Name";
  info.former_names = {"Middle", "Old"};
  const fs::path expected = base / "New_ Name" / "user";

  // Nobody has played it yet.
  EXPECT_TRUE(info.ClaimDataDirectory(base) == expected);
  EXPECT_TRUE(!fs::exists(base / "New_ Name"));

  // A folder somebody made without putting anything into it does not count.
  write("Old", "old");
  fs::create_directories(expected);
  EXPECT_TRUE(info.ClaimDataDirectory(base) == expected);
  EXPECT_TRUE(read(expected) == "old");
  EXPECT_TRUE(!fs::exists(base / "Old"));

  // What is there is never replaced, such as by playing the old version again.
  write("Middle", "middle");
  EXPECT_TRUE(info.ClaimDataDirectory(base) == expected);
  EXPECT_TRUE(read(expected) == "old");
  EXPECT_TRUE(read(base / "Middle" / "user") == "middle");

  // The first name in the list wins, and other files next to it stay.
  fs::remove_all(base / "New_ Name");
  write("Old", "old");
  std::ofstream(base / "Middle" / "other.txt") << "x";
  EXPECT_TRUE(read(info.ClaimDataDirectory(base)) == "middle");
  EXPECT_TRUE(fs::exists(base / "Middle" / "other.txt"));
  EXPECT_TRUE(read(base / "Old" / "user") == "old");

  // Better the old place than an empty one, when they cannot be moved.
  fs::remove_all(base / "New_ Name");
  std::ofstream(base / "New_ Name") << "in the way";
  EXPECT_TRUE(info.ClaimDataDirectory(base) == base / "Old" / "user");
  EXPECT_TRUE(read(base / "Old" / "user") == "old");
  fs::remove_all(base);
}

WIESEL_TEST(NamesAndDirectionsOfAGameAreSaved) {
  const std::filesystem::path path =
      std::filesystem::temp_directory_path() / "wiesel_names.wgame";
  const auto reload = [&path](const GameInfo& info) {
    info.Save(path);
    return GameInfo::Load(path);
  };
  GameInfo info;
  std::unique_ptr<GameInfo> loaded = reload(info);
  EXPECT_TRUE(loaded && loaded->former_names.empty());
  EXPECT_TRUE(loaded->orientations.landscape && !loaded->orientations.portrait);

  info.former_names = {"Older Name", "Oldest Name"};
  info.orientations.portrait = true;
  loaded = reload(info);
  EXPECT_TRUE(loaded->former_names == info.former_names);
  EXPECT_TRUE(loaded->orientations.landscape && loaded->orientations.portrait);

  info.orientations.landscape = false;
  loaded = reload(info);
  EXPECT_TRUE(!loaded->orientations.landscape && loaded->orientations.portrait);
  std::filesystem::remove(path);
}

WIESEL_TEST(UserFilesHoldAnyBytesAndAreListed) {
  UserFiles files("list");
  std::string bytes;
  for (int i = 0; i < 1000; i++) {
    bytes.push_back(static_cast<char>(i));
  }
  EXPECT_TRUE(files.vfs.WriteUserFile("user://replays/b.run", bytes));
  EXPECT_TRUE(files.Read("user://replays/b.run") == bytes);
  EXPECT_TRUE(files.vfs.WriteUserFile("user://replays/a.run", ""));
  EXPECT_TRUE(files.vfs.WriteUserFile("user://replays/old/c.run", "c"));
  EXPECT_TRUE(files.vfs.WriteUserFile("user://save.txt", "1"));

  const std::vector<std::string> replays = {"user://replays/a.run",
                                            "user://replays/b.run"};
  EXPECT_TRUE(files.vfs.ListUserFiles("user://replays") == replays);
  EXPECT_TRUE(files.vfs.ListUserFiles("user://replays/") == replays);
  EXPECT_TRUE(files.vfs.ListUserFiles("user://") ==
              std::vector<std::string>{"user://save.txt"});
  EXPECT_TRUE(files.vfs.ListUserFiles("user://none").empty());
  // Nothing outside of it.
  EXPECT_TRUE(files.vfs.WriteFile("app://secret.txt", "s"));
  EXPECT_TRUE(files.vfs.ListUserFiles("app://").empty());
  EXPECT_TRUE(files.vfs.ListUserFiles("user://../app").empty());
}

WIESEL_TEST(UserFolderIsMadeAndHasAnAddress) {
  UserFiles files("folder");
  const auto runs = files.vfs.MakeUserFolder("user://my runs/\xC5\x9F");
  EXPECT_TRUE(runs && std::filesystem::is_directory(*runs));
  EXPECT_TRUE(std::filesystem::equivalent(*files.vfs.MakeUserFolder("user://"),
                                          files.root / "user"));
  // Not a folder, and not the player's.
  EXPECT_TRUE(files.vfs.WriteUserFile("user://save.txt", "1"));
  EXPECT_TRUE(!files.vfs.MakeUserFolder("user://save.txt"));
  EXPECT_TRUE(!files.vfs.MakeUserFolder("user://../app"));
  EXPECT_TRUE(!files.vfs.MakeUserFolder("app://"));

  const std::string url = dialogs::FileUrl(*runs);
  EXPECT_TRUE(url.starts_with("file:///"));
  EXPECT_TRUE(url.ends_with("/user/my%20runs/%C5%9F"));
}
