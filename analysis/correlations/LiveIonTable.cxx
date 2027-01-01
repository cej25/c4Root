#include "LiveIonTable.h"
#include "IonTable.h"

#include "TString.h"

#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <condition_variable>
#include <cstring>
#include <ctime>
#include <deque>
#include <filesystem>
#include <map>
#include <mutex>
#include <regex>
#include <system_error>
#include <thread>
#include <utility>

namespace
{
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

constexpr std::size_t kLongestQueue = 4;            // Tables waiting for the disk
constexpr std::size_t kLargestTable = 20'000'000;   // Bytes. Hand over earlier than the interval from here on.
constexpr std::chrono::seconds kLongestWait{10};    // For the disk, at the end of the run
constexpr std::chrono::seconds kBetweenReports{60};

std::string UtcTime()
{
    const auto now = std::time(nullptr);
    std::tm parts{};
    gmtime_r(&now, &parts);
    char text[32];
    std::strftime(text, sizeof(text), "%Y%m%d-%H%M%S", &parts);
    return text;
}
}

// Everything the thread uses. No ROOT calls here, because ROOT is not prepared for threads.
struct LiveIonTable::Writer
{
    struct Table
    {
        std::string name;
        std::vector<char> bytes;
        ULong64_t ions;
    };

    Writer(std::string path, std::size_t limit) : folder(std::move(path)), maximumBytes(limit) {}

    const fs::path folder;
    const std::size_t maximumBytes;

    std::mutex mutex;
    std::condition_variable changed;
    std::deque<Table> queue;
    bool stop = false;
    bool finished = false;
    std::string problem; // Latest reason why ions are missing

    std::atomic<ULong64_t> savedIons{0};
    std::atomic<ULong64_t> lostIons{0};

    void Lose(ULong64_t ions, const std::string& reason)
    {
        std::lock_guard<std::mutex> lock(mutex);
        problem = reason;
        lostIons += ions;
    }

    void Run()
    {
        // Also the tables of earlier runs count for the size of the folder. Names sort by time.
        static const std::regex pattern("ions_[0-9]{8}-[0-9]{6}_[0-9]{8}-[0-9]{6}-[0-9]+-[0-9]+_[0-9]+\\.root");
        std::map<std::string, std::size_t> files;
        std::size_t total = 0;
        std::error_code error;
        for (fs::directory_iterator entry(folder, error), end; !error && entry != end; entry.increment(error))
        {
            const auto name = entry->path().filename().string();
            std::error_code ignored;
            if (!std::regex_match(name, pattern)) continue;
            const auto size = entry->file_size(ignored);
            if (!ignored) total += files[name] = size;
        }

        std::unique_lock<std::mutex> lock(mutex);
        while (true)
        {
            changed.wait(lock, [this] { return stop || !queue.empty(); });
            if (queue.empty()) break;
            const auto table = std::move(queue.front());
            queue.pop_front();
            lock.unlock();

            // Make room first, so that the folder never exceeds its limit.
            while (!files.empty() && total + table.bytes.size() > maximumBytes)
            {
                std::error_code ignored;
                fs::remove(folder / files.begin()->first, ignored);
                total -= files.begin()->second;
                files.erase(files.begin());
            }
            const int failure = Write(table);
            if (failure != 0) Lose(table.ions, "cannot write to " + folder.string() + ": " + std::strerror(failure));
            else
            {
                savedIons += table.ions;
                total += files[table.name] = table.bytes.size();
            }
            lock.lock();
        }
        finished = true;
        changed.notify_all();
    }

    // Returns 0 or the error number.
    int Write(const Table& table) const
    {
        const auto temporary = (folder / ("." + table.name + ".part")).string();
        const int file = ::open(temporary.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
        if (file < 0) return errno;
        int failure = 0;
        for (std::size_t done = 0; done < table.bytes.size() && failure == 0;)
        {
            const auto written = ::write(file, table.bytes.data() + done, table.bytes.size() - done);
            if (written > 0) done += written;
            else if (written == 0) failure = EIO;
            else if (errno != EINTR) failure = errno;
        }
        if (::close(file) != 0 && failure == 0) failure = errno;
        if (failure == 0 && ::rename(temporary.c_str(), (folder / table.name).c_str()) != 0) failure = errno;
        if (failure != 0) ::unlink(temporary.c_str());
        return failure;
    }
};

std::unique_ptr<LiveIonTable> LiveIonTable::Create(const Settings& settings, std::string& problem)
{
    std::error_code error;
    fs::create_directories(settings.folder, error);
    if (!fs::is_directory(settings.folder, error) || ::access(settings.folder.c_str(), W_OK | X_OK) != 0)
    {
        problem = "the folder " + settings.folder + " cannot be made or written to";
        return nullptr;
    }

    std::unique_ptr<LiveIonTable> live(new LiveIonTable);
    live->fSettings = settings;
    static int count = 0;
    live->fRun = UtcTime() + "-" + std::to_string(::getpid()) + "-" + std::to_string(++count);
    if (!live->StartTable())
    {
        problem = "a table in memory could not be made";
        return nullptr;
    }
    live->fWriter = std::make_shared<Writer>(settings.folder, settings.maximumBytes);

    // Ctrl-C and other signals belong to the run, so the thread must not receive them.
    sigset_t all, previous;
    sigfillset(&all);
    pthread_sigmask(SIG_SETMASK, &all, &previous);
    try
    {
        std::thread([writer = live->fWriter] { writer->Run(); }).detach();
    }
    catch (const std::system_error& failure)
    {
        problem = std::string("no thread: ") + failure.what();
    }
    pthread_sigmask(SIG_SETMASK, &previous, nullptr);
    if (problem.empty()) return live;
    live->fWriter.reset();
    return nullptr;
}

LiveIonTable::~LiveIonTable()
{
    Close();
}

bool LiveIonTable::StartTable()
{
    fStart = Clock::now();
    fTable = IonTable::CreateInMemory(fSettings.window, fSettings.gammaDetectors, fSettings.betweenSpills);
    return fTable != nullptr;
}

void LiveIonTable::Fill(IonRow& row)
{
    if (fTable) fTable->Fill(row);
}

std::string LiveIonTable::Update()
{
    if (!fWriter) return {};
    const auto now = Clock::now();
    if (now - fStart >= fSettings.interval || (fTable && fTable->Bytes() > kLargestTable))
    {
        HandOver();
        StartTable();
    }

    const ULong64_t lost = fWriter->lostIons;
    if (lost == fReported || (fReported > 0 && now - fLastReport < kBetweenReports)) return {};
    fReported = lost;
    fLastReport = now;
    std::lock_guard<std::mutex> lock(fWriter->mutex);
    return std::to_string(lost) + " ions are missing from the live ion table so far: " + fWriter->problem;
}

void LiveIonTable::HandOver()
{
    if (!fTable || fTable->Entries() == 0) return;
    Writer::Table table;
    table.name = TString::Format("ions_%s_%s_%05u.root", UtcTime().c_str(), fRun.c_str(), fNumber++).Data();
    table.ions = fTable->Entries();
    table.bytes = fTable->CloseInMemory();
    fTable.reset();
    if (table.bytes.empty())
    {
        fWriter->Lose(table.ions, "a table in memory could not be completed");
        return;
    }
    const auto ions = table.ions;
    {
        std::lock_guard<std::mutex> lock(fWriter->mutex);
        if (fWriter->queue.size() < kLongestQueue)
        {
            fWriter->queue.push_back(std::move(table));
            fWriter->changed.notify_all();
            return;
        }
    }
    fWriter->Lose(ions, "writing to " + fSettings.folder + " is too slow");
}

void LiveIonTable::Close()
{
    if (!fWriter || fWriter->stop) return;
    HandOver();
    fTable.reset();
    std::unique_lock<std::mutex> lock(fWriter->mutex);
    fWriter->stop = true;
    fWriter->changed.notify_all();
    // A disk that does not answer would hold up the end of the run, so leave the thread to itself then.
    if (fWriter->changed.wait_for(lock, kLongestWait, [this] { return fWriter->finished; })) return;
    fWriter->problem = "writing to " + fSettings.folder + " did not finish";
    for (const auto& table : fWriter->queue) fWriter->lostIons += table.ions;
}

std::string LiveIonTable::Summary() const
{
    std::lock_guard<std::mutex> lock(fWriter->mutex);
    auto text = std::to_string(fWriter->savedIons) + " ions in " + fSettings.folder;
    if (fWriter->lostIons > 0) text += ", " + std::to_string(fWriter->lostIons) + " ions lost: " + fWriter->problem;
    return text;
}
