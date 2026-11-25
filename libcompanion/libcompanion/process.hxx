// Copyright (c) the IW4x authors (see the AUTHORS file).
// SPDX-License-Identifier: GPL-3.0-only WITH AdditionRef-IW4x-Exception-1.1

#pragma once

#include <cstdint>
#include <cstddef> // size_t

#include <libcompanion/types.hxx>
#include <libcompanion/registration.hxx>

namespace companion
{
  // Linux game registration lookup through the process tree.
  //
  // Steam reports a game with the pid of the process it tracks for it
  // (reaper, pressure-vessel, one of Proton's Wine processes, etc). The
  // game's record is keyed by the pid of its prefix's wineserver as seen in
  // the Steam Runtime container (see protocol.hxx). So we search the
  // reported process and its descendants breadth-first. For each process we
  // try the record under each of its pids, one per pid namespace the
  // process is in (the NSpid line of /proc/<pid>/status). The process start
  // time, which is the same in all the namespaces, distinguishes its record
  // from a stale one of an earlier process with the same pid.
  //
  // Without the Steam Runtime container Proton's wineserver daemonizes and
  // is reparented to init (or to a subreaper), as is the game, so neither
  // is in the tracked process's tree. The tracked process (Proton's
  // steam.exe stub) shares the Wine prefix with them. So if the tree has no
  // record, we look up the wineserver of the reported process's prefix and
  // try its record. The prefix is the WINEPREFIX environment variable,
  // which Proton always sets.
  //
  // The 64-bit Steam client runs in a Steam Runtime container, which is a
  // child user namespace, and the kernel doesn't let a process read the
  // environment of a process outside its user namespace. So in this client
  // we cannot read WINEPREFIX of a Proton started outside of Steam (for
  // example, by the IW4x launcher). What we can do is derive the prefix from
  // the reported game the way Proton lays it out: steamapps/compatdata/<app>/
  // pfx in one of the Steam libraries, where app is the game's app id or,
  // for a non-Steam shortcut, the shortcut's app id. So if both of the above
  // find nothing, we try the wineserver of this prefix.
  //
  // A launcher can also keep its prefixes elsewhere (umu, Lutris, etc). The
  // command line is readable across the namespaces, though, and Proton runs
  // its steam.exe stub with the game's executable as the first argument. So
  // as a last resort we look for an executable file (see unix_executable in
  // protocol.hxx) that names the same file and try its wineserver's record.
  // If two running games name the same file, we can't tell which one Steam
  // reports and use neither.
  //
  // The search and the parsing of the /proc file formats only depend on
  // the file contents. The caller provides the reading functions (see
  // process_source): the Linux platform layer in Companion and a
  // process tree description in the tests.
  //
  // Every GamesPlayed report triggers a search on Steam's network thread.
  // To keep that thread responsive the search visits a bounded number of
  // processes (see search_capacity) and uses no dynamic memory.
  //

  // Maximum number of processes to search. A game under Proton consists of
  // a few dozen processes, so a larger tree is something else (for example,
  // a whole desktop session).
  //
  inline constexpr std::size_t search_capacity (256);

  // Maximum number of the Steam client's ancestors to check (see
  // search_outcome).
  //
  inline constexpr std::size_t ancestor_capacity (64);

  // Maximum pid namespace depth (the kernel's MAX_PID_NS_LEVEL).
  //
  inline constexpr std::size_t namespace_capacity (32);

  // Read buffer size. It is sufficient for the stat and status files and
  // for the children lists of about 500 processes.
  //
  inline constexpr std::size_t proc_file_capacity (4096);

  // Maximum number of environment bytes to scan for the Wine prefix, which
  // is at most 32 reads of proc_file_capacity bytes. The environment of a
  // Proton process is a few kilobytes.
  //
  inline constexpr std::size_t environment_capacity (131072);

  // Reading functions for /proc (as seen by the Steam client) and for the
  // record files.
  //
  // Each function reads the file of the specified process into the buffer
  // and returns the file size. It returns 0 if the file doesn't exist (for
  // example, the process has exited). If the file doesn't fit, then the
  // buffer contains its beginning and the returned size exceeds the buffer
  // size.
  //
  struct process_source
  {
    // Process stat and status files in /proc.
    //
    std::size_t (*stat)   (process_id, mutable_bytes) noexcept;
    std::size_t (*status) (process_id, mutable_bytes) noexcept;

    // Concatenated /proc/<pid>/task/<tid>/children of all the process's
    // tasks.
    //
    std::size_t (*children) (process_id, mutable_bytes) noexcept;

    // Process environment in /proc (NUL-terminated entries). It can exceed
    // any buffer we are prepared to use, so it is read in parts: the
    // function reads the part that starts at the offset and returns its
    // size, which is 0 at the end of the file.
    //
    std::size_t (*environment) (process_id,
                                std::size_t offset,
                                mutable_bytes) noexcept;

    // Wineserver's record file (see unix_record_path()). The file must be a
    // regular file owned by the current user.
    //
    std::size_t (*record) (process_id wineserver, mutable_bytes) noexcept;

    // Return the wineserver of the Wine prefix as seen by the process. The
    // prefix is the NUL-terminated absolute path of the prefix directory.
    // Return 0 if no wineserver runs for the prefix or we can't determine
    // it.
    //
    process_id (*wineserver) (process_id, const char* prefix) noexcept;

    // Return the wineserver of the app's Wine prefix that Proton keeps in
    // the Steam libraries (see above). Return 0 if no wineserver runs for
    // such a prefix or we can't determine it.
    //
    process_id (*compat_wineserver) (std::uint32_t app) noexcept;

    // Process command line in /proc (NUL-terminated arguments).
    //
    std::size_t (*command_line) (process_id, mutable_bytes) noexcept;

    // Wineservers that have an executable file, as a list of pids each
    // followed by a space (the format of the children list).
    //
    std::size_t (*executables) (mutable_bytes) noexcept;

    // Wineserver's executable file (see unix_executable_path()). The same
    // requirements as for the record file apply.
    //
    std::size_t (*executable) (process_id wineserver, mutable_bytes) noexcept;

    // Return true if the two absolute paths name the same file.
    //
    bool (*same_file) (const char*, const char*) noexcept;
  };

  // Return the app id that names the compatdata directory of the game (the
  // app id of a Steam app and the shortcut's app id of a non-Steam shortcut)
  // or 0 if the game has none.
  //
  std::uint32_t
  compat_app (cgame_id) noexcept;

  enum class search_outcome: std::uint8_t
  {
    found,
    related,  // Process is the Steam client or its ancestor (its tree
              // contains every game, so it is not searched).
    none,     // No record in the process tree or for its Wine prefix.
    overflow  // No record in the first search_capacity processes or for
              // the Wine prefixes.
  };

  // Return the outcome name (for example, related).
  //
  const char*
  search_outcome_name (search_outcome) noexcept;

  // Search the tree of the specified process that Steam reports for the
  // specified game for its game's registration. Here self is the Steam
  // client process.
  //
  search_outcome
  find_registration (const process_source&,
                     process_id self,
                     process_id,
                     cgame_id,
                     registration&) noexcept;
}
