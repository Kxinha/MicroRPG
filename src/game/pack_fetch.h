// Downloads the missing audio packs once, in the background, with the system's curl (wget as a
// second choice on Linux; Windows 10 and 11 ship curl.exe). The game has no HTTP code of its own.
// port: game_audio.gd _download/_downloaded (GitHub first, GitLab second, retry after 60 s).
#pragma once
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct PackFetch {
    PackFetch() = default;
    PackFetch(const PackFetch&) = delete;
    PackFetch& operator=(const PackFetch&) = delete;
    ~PackFetch() { stop(); }

    // starts once: downloads the packs AUDIO_PACKS[i] for every i in `missing` into dir
    void start(const std::string& dir, const std::vector<int>& missing);
    bool started() const { return run; }
    // full paths of the packs that finished since the last call
    std::vector<std::string> take_ready();
    // one line for the menu while a pack downloads, empty otherwise
    std::string status() const;
    // the game closes: the download stops at once (the .part file is left for the next start to redo)
    void stop();

private:
    void work(std::string dir, std::vector<int> missing);
    int download(const std::string& url, const std::string& out); // exit code, -1 = no curl or wget
    int spawn_wait(std::vector<std::string> args);                  // -1 = the program is missing
    bool pause(int seconds);                                          // false when stopped meanwhile

    bool run = false;
    std::thread th;
    mutable std::mutex mu;
    std::condition_variable cv;
    bool cancel = false;
    std::vector<std::string> ready;
    int cur = -1;          // AUDIO_PACKS index downloading now
    std::string cur_part;  // its .part file
    long long child = 0;   // curl's pid (Linux) or process handle (Windows)
};
