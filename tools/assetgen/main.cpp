// assetgen <projectRoot> [env|creatures|items|audio ...]: paints and synthesises every generated asset.
// Output files are ordinary PNG/WAV and can be replaced by hand-made ones of the same layout.
#include "Canvas.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>

int main(int argc, char** argv) {
    std::string root = argc > 1 ? argv[1] : ".";
    auto want = [&](const char* s) { if (argc < 3) return true; for (int i = 2; i < argc; i++) if (std::string(argv[i]) == s) return true; return false; };
    std::vector<Job> jobs;
    if (want("audio")) audioJobs(root, jobs);
    if (want("env")) environmentJobs(root, jobs);
    if (want("creatures")) creatureJobs(root, jobs);
    if (want("items")) itemJobs(root, jobs);
    auto t0 = std::chrono::steady_clock::now();
    std::atomic<size_t> next{0};
    std::vector<std::thread> pool;
    int n = std::max(2, (int)std::thread::hardware_concurrency() - 2);
    for (int i = 0; i < n; i++) pool.emplace_back([&] { for (size_t k; (k = next++) < jobs.size();) jobs[k].run(); });
    for (auto& t : pool) t.join();
    std::printf("%zu assets in %.1fs\n", jobs.size(), std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    return 0;
}
