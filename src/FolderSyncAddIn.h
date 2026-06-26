#ifndef FOLDERSYNCADDIN_H
#define FOLDERSYNCADDIN_H

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <string>
#include <thread>

#include "Component.h"

class FolderSyncAddIn final : public Component {
public:
    const char *Version = u8"1.1.0";

    FolderSyncAddIn();
    ~FolderSyncAddIn() override;

    void stopChildResources() override;

private:
    std::string extensionName() override;

    void setSyncMarker(const variant_t &folderPath);

    std::tm getLastSyncTime(const variant_t &folderPath);

    void getModifiedFiles(const variant_t &folderPath,
                          variant_t &fileNames,
                          variant_t &modifiedDates);

    void getModifiedFilesSince(const variant_t &folderPath,
                               const variant_t &sinceDate,
                               variant_t &fileNames,
                               variant_t &modifiedDates);

    std::string getModifiedFilesJson(const variant_t &folderPath);

    std::string getModifiedFilesJsonSince(const variant_t &folderPath,
                                          const variant_t &sinceDate);

    void startWatching(const variant_t &folderPath, const variant_t &intervalSeconds);

    void stopWatching();

    bool isWatching();

    void scanFolder(const std::string &folderPath,
                    const std::chrono::system_clock::time_point &since,
                    string_array_t &names,
                    date_array_t &dates) const;

    std::string buildModifiedJson(const std::string &folderPath,
                                  const variant_t *sinceDate) const;

    void watchLoop();

    void ensureSyncMarker(const std::string &folderPath);

    std::chrono::system_clock::time_point resolveSinceTime(const std::string &folderPath,
                                                           const variant_t *sinceDate) const;

    static std::string normalizePath(const std::string &path);

    static std::string escapeJson(const std::string &value);

    static std::tm toTm(const std::chrono::system_clock::time_point &tp);

    static std::chrono::system_clock::time_point fromTm(const std::tm &value);

    void loadState();

    void saveState() const;

    std::string stateFilePath() const;

    std::shared_ptr<variant_t> recursive_property;
    std::shared_ptr<variant_t> include_hidden_property;
    std::shared_ptr<variant_t> state_file_property;

    mutable std::mutex state_mutex;
    std::map<std::string, std::chrono::system_clock::time_point> sync_markers;

    mutable std::mutex watch_mutex;
    std::condition_variable watch_cv;
    std::thread watch_thread;
    std::atomic<bool> watch_stop{true};
    std::string watch_folder;
    int watch_interval_sec = 1;
};

#endif // FOLDERSYNCADDIN_H
