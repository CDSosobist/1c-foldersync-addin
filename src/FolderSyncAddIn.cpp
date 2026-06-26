#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <numeric>
#include <sstream>
#include <stdexcept>

#include "FolderSyncAddIn.h"

namespace fs = std::filesystem;

std::string FolderSyncAddIn::extensionName() {
    return "FolderSync";
}

FolderSyncAddIn::FolderSyncAddIn() {
    recursive_property = std::make_shared<variant_t>(false);
    include_hidden_property = std::make_shared<variant_t>(false);
    state_file_property = std::make_shared<variant_t>(std::string(""));

    AddProperty(L"Version", L"Версия", [&]() {
        return std::make_shared<variant_t>(std::string(Version));
    });

    AddProperty(L"Recursive", L"Рекурсивно", recursive_property);
    AddProperty(L"IncludeHidden", L"ВключатьСкрытые", include_hidden_property);
    AddProperty(L"StateFilePath", L"ПутьКФайлуСостояния", state_file_property);

    AddMethod(L"SetSyncMarker", L"УстановитьМеткуСинхронизации", this,
              &FolderSyncAddIn::setSyncMarker);
    AddMethod(L"GetLastSyncTime", L"ПолучитьВремяПоследнейСинхронизации", this,
              &FolderSyncAddIn::getLastSyncTime);
    AddMethod(L"GetModifiedFiles", L"ПолучитьИзмененныеФайлы", this,
              &FolderSyncAddIn::getModifiedFiles);
    AddMethod(L"GetModifiedFilesSince", L"ПолучитьИзмененныеФайлыСДаты", this,
              &FolderSyncAddIn::getModifiedFilesSince);
    AddMethod(L"GetModifiedFilesJson", L"ПолучитьИзмененныеФайлыJSON", this,
              &FolderSyncAddIn::getModifiedFilesJson);
    AddMethod(L"GetModifiedFilesJsonSince", L"ПолучитьИзмененныеФайлыJSONСДаты", this,
              &FolderSyncAddIn::getModifiedFilesJsonSince);
    AddMethod(L"StartWatching", L"НачатьНаблюдение", this,
              &FolderSyncAddIn::startWatching, {{1, 1}});
    AddMethod(L"StopWatching", L"ОстановитьНаблюдение", this,
              &FolderSyncAddIn::stopWatching);
    AddMethod(L"IsWatching", L"НаблюдениеАктивно", this,
              &FolderSyncAddIn::isWatching);

    loadState();
}

FolderSyncAddIn::~FolderSyncAddIn() {
    stopChildResources();
}

void FolderSyncAddIn::stopChildResources() {
    stopWatching();
}

void FolderSyncAddIn::setSyncMarker(const variant_t &folderPath) {
    if (!std::holds_alternative<std::string>(folderPath)) {
        throw std::runtime_error(u8"Путь к папке должен быть строкой");
    }

    const auto path = normalizePath(std::get<std::string>(folderPath));
    if (!fs::exists(path) || !fs::is_directory(path)) {
        throw std::runtime_error(u8"Папка не существует: " + path);
    }

    std::lock_guard<std::mutex> lock(state_mutex);
    sync_markers[path] = std::chrono::system_clock::now();
    saveState();
}

std::tm FolderSyncAddIn::getLastSyncTime(const variant_t &folderPath) {
    if (!std::holds_alternative<std::string>(folderPath)) {
        throw std::runtime_error(u8"Путь к папке должен быть строкой");
    }

    const auto path = normalizePath(std::get<std::string>(folderPath));

    std::lock_guard<std::mutex> lock(state_mutex);
    const auto it = sync_markers.find(path);
    if (it == sync_markers.end()) {
        throw std::runtime_error(u8"Для папки не установлена метка синхронизации: " + path);
    }

    return toTm(it->second);
}

void FolderSyncAddIn::getModifiedFiles(const variant_t &folderPath,
                                       variant_t &fileNames,
                                       variant_t &modifiedDates) {
    getModifiedFilesSince(folderPath, UNDEFINED, fileNames, modifiedDates);
}

void FolderSyncAddIn::getModifiedFilesSince(const variant_t &folderPath,
                                            const variant_t &sinceDate,
                                            variant_t &fileNames,
                                            variant_t &modifiedDates) {
    if (!std::holds_alternative<std::string>(folderPath)) {
        throw std::runtime_error(u8"Путь к папке должен быть строкой");
    }

    const auto path = normalizePath(std::get<std::string>(folderPath));
    const auto since = resolveSinceTime(path, &sinceDate);

    string_array_t names;
    date_array_t dates;
    scanFolder(path, since, names, dates);

    fileNames = names;
    modifiedDates = dates;
}

std::string FolderSyncAddIn::getModifiedFilesJson(const variant_t &folderPath) {
    if (!std::holds_alternative<std::string>(folderPath)) {
        throw std::runtime_error(u8"Путь к папке должен быть строкой");
    }

    const auto path = normalizePath(std::get<std::string>(folderPath));
    return buildModifiedJson(path, nullptr);
}

std::string FolderSyncAddIn::getModifiedFilesJsonSince(const variant_t &folderPath,
                                                       const variant_t &sinceDate) {
    if (!std::holds_alternative<std::string>(folderPath)) {
        throw std::runtime_error(u8"Путь к папке должен быть строкой");
    }

    const auto path = normalizePath(std::get<std::string>(folderPath));
    return buildModifiedJson(path, &sinceDate);
}

void FolderSyncAddIn::startWatching(const variant_t &folderPath, const variant_t &intervalSeconds) {
    if (!std::holds_alternative<std::string>(folderPath)) {
        throw std::runtime_error(u8"Путь к папке должен быть строкой");
    }

    if (!std::holds_alternative<int32_t>(intervalSeconds)) {
        throw std::runtime_error(u8"Интервал должен быть целым числом секунд");
    }

    const auto interval = std::get<int32_t>(intervalSeconds);
    if (interval < 1) {
        throw std::runtime_error(u8"Интервал наблюдения должен быть не меньше 1 секунды");
    }

    const auto path = normalizePath(std::get<std::string>(folderPath));
    if (!fs::exists(path) || !fs::is_directory(path)) {
        throw std::runtime_error(u8"Папка не существует: " + path);
    }

    stopWatching();

    ensureSyncMarker(path);
    SetEventBufferDepth(128);

    {
        std::lock_guard<std::mutex> lock(watch_mutex);
        watch_folder = path;
        watch_interval_sec = interval;
        watch_stop = false;
        watch_thread = std::thread(&FolderSyncAddIn::watchLoop, this);
    }
}

void FolderSyncAddIn::stopWatching() {
    {
        std::lock_guard<std::mutex> lock(watch_mutex);
        if (watch_stop.load()) {
            return;
        }
        watch_stop = true;
    }

    watch_cv.notify_all();

    if (watch_thread.joinable()) {
        watch_thread.join();
    }

    std::lock_guard<std::mutex> lock(watch_mutex);
    watch_folder.clear();
    watch_stop = true;
}

bool FolderSyncAddIn::isWatching() {
    return !watch_stop.load();
}

void FolderSyncAddIn::watchLoop() {
    while (true) {
        std::string folder;
        int interval = 1;

        {
            std::lock_guard<std::mutex> lock(watch_mutex);
            if (watch_stop.load()) {
                return;
            }
            folder = watch_folder;
            interval = watch_interval_sec;
        }

        try {
            const auto json = buildModifiedJson(folder, nullptr);
            if (json.size() > 2) { // not "[]"
                ExternalEvent("FolderSync", "FilesChanged", json);
            }
        } catch (const std::exception &e) {
            ExternalEvent("FolderSync", "WatchError", e.what());
        } catch (...) {
            ExternalEvent("FolderSync", "WatchError", u8"Неизвестная ошибка наблюдения");
        }

        std::unique_lock<std::mutex> lock(watch_mutex);
        if (watch_cv.wait_for(lock, std::chrono::seconds(interval), [this] {
            return watch_stop.load();
        })) {
            return;
        }
    }
}

void FolderSyncAddIn::ensureSyncMarker(const std::string &folderPath) {
    std::lock_guard<std::mutex> lock(state_mutex);
    if (sync_markers.find(folderPath) == sync_markers.end()) {
        sync_markers[folderPath] = std::chrono::system_clock::now();
        saveState();
    }
}

std::string FolderSyncAddIn::buildModifiedJson(const std::string &folderPath,
                                               const variant_t *sinceDate) const {
    const auto since = resolveSinceTime(folderPath, sinceDate);

    string_array_t names;
    date_array_t dates;
    scanFolder(folderPath, since, names, dates);

    std::ostringstream json;
    json << "[";
    for (size_t i = 0; i < names.size(); ++i) {
        if (i > 0) {
            json << ",";
        }
        json << "{\"FileName\":\"" << escapeJson(names[i]) << "\",\"ModifiedDate\":\"";
        json << std::put_time(&dates[i], "%Y-%m-%dT%H:%M:%S");
        json << "\",\"FolderPath\":\"" << escapeJson(folderPath) << "\"}";
    }
    json << "]";
    return json.str();
}

std::string FolderSyncAddIn::escapeJson(const std::string &value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (const char ch : value) {
        switch (ch) {
            case '"':
                escaped += "\\\"";
                break;
            case '\\':
                escaped += "\\\\";
                break;
            case '\n':
                escaped += "\\n";
                break;
            case '\r':
                escaped += "\\r";
                break;
            case '\t':
                escaped += "\\t";
                break;
            default:
                escaped += ch;
                break;
        }
    }
    return escaped;
}

void FolderSyncAddIn::scanFolder(const std::string &folderPath,
                                 const std::chrono::system_clock::time_point &since,
                                 string_array_t &names,
                                 date_array_t &dates) const {
    if (!fs::exists(folderPath) || !fs::is_directory(folderPath)) {
        throw std::runtime_error(u8"Папка не существует: " + folderPath);
    }

    const bool recursive = std::holds_alternative<bool>(*recursive_property)
                           && std::get<bool>(*recursive_property);
    const bool includeHidden = std::holds_alternative<bool>(*include_hidden_property)
                               && std::get<bool>(*include_hidden_property);

    const auto options = recursive
                         ? fs::directory_options::skip_permission_denied
                         : (fs::directory_options::skip_permission_denied);

    const auto processEntry = [&](const fs::directory_entry &entry) {
        if (!entry.is_regular_file()) {
            return;
        }

        const auto fileName = entry.path().filename().string();
        if (!includeHidden && !fileName.empty() && fileName[0] == '.') {
            return;
        }

        std::error_code ec;
        const auto mtime = fs::last_write_time(entry, ec);
        if (ec) {
            return;
        }

        const auto sctp = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
                mtime - fs::file_time_type::clock::now() + std::chrono::system_clock::now());

        if (sctp <= since) {
            return;
        }

        names.push_back(fileName);
        dates.push_back(toTm(sctp));
    };

    if (recursive) {
        for (const auto &entry : fs::recursive_directory_iterator(folderPath, options)) {
            processEntry(entry);
        }
    } else {
        for (const auto &entry : fs::directory_iterator(folderPath, options)) {
            processEntry(entry);
        }
    }

    std::vector<size_t> order(names.size());
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        return names[a] < names[b];
    });

    string_array_t sortedNames;
    date_array_t sortedDates;
    sortedNames.reserve(names.size());
    sortedDates.reserve(dates.size());
    for (const auto idx : order) {
        sortedNames.push_back(names[idx]);
        sortedDates.push_back(dates[idx]);
    }

    names = std::move(sortedNames);
    dates = std::move(sortedDates);
}

std::chrono::system_clock::time_point FolderSyncAddIn::resolveSinceTime(
        const std::string &folderPath,
        const variant_t *sinceDate) const {
    if (sinceDate != nullptr && !std::holds_alternative<std::monostate>(*sinceDate)) {
        if (!std::holds_alternative<std::tm>(*sinceDate)) {
            throw std::runtime_error(u8"Дата синхронизации должна иметь тип Дата");
        }
        return fromTm(std::get<std::tm>(*sinceDate));
    }

    std::lock_guard<std::mutex> lock(state_mutex);
    const auto it = sync_markers.find(folderPath);
    if (it == sync_markers.end()) {
        throw std::runtime_error(
                u8"Для папки не установлена метка синхронизации. "
                u8"Вызовите УстановитьМеткуСинхронизации() или передайте дату явно.");
    }
    return it->second;
}

std::string FolderSyncAddIn::normalizePath(const std::string &path) {
    std::error_code ec;
    const auto normalized = fs::weakly_canonical(fs::path(path), ec);
    if (!ec) {
        return normalized.string();
    }
    return fs::path(path).lexically_normal().string();
}

std::tm FolderSyncAddIn::toTm(const std::chrono::system_clock::time_point &tp) {
    const auto tt = std::chrono::system_clock::to_time_t(tp);
    std::tm result{};
#ifdef _WINDOWS
    localtime_s(&result, &tt);
#else
    localtime_r(&tt, &result);
#endif
    return result;
}

std::chrono::system_clock::time_point FolderSyncAddIn::fromTm(const std::tm &value) {
    std::tm copy = value;
    copy.tm_isdst = -1;
    const auto tt = std::mktime(&copy);
    if (tt == -1) {
        throw std::runtime_error(u8"Некорректная дата");
    }
    return std::chrono::system_clock::from_time_t(tt);
}

std::string FolderSyncAddIn::stateFilePath() const {
    if (std::holds_alternative<std::string>(*state_file_property)) {
        const auto &custom = std::get<std::string>(*state_file_property);
        if (!custom.empty()) {
            return custom;
        }
    }

    const char *home = nullptr;
#ifdef _WINDOWS
    home = std::getenv("USERPROFILE");
#else
    home = std::getenv("HOME");
#endif
    if (home == nullptr) {
#ifdef _WINDOWS
        home = "C:\\Temp";
#else
        home = "/tmp";
#endif
    }
    return (fs::path(home) / ".1c-foldersync" / "state.json").string();
}

void FolderSyncAddIn::loadState() {
    std::lock_guard<std::mutex> lock(state_mutex);
    sync_markers.clear();

    const auto path = stateFilePath();
    std::ifstream in(path);
    if (!in.is_open()) {
        return;
    }

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }

        const auto sep = line.find('\t');
        if (sep == std::string::npos) {
            continue;
        }

        const auto folder = line.substr(0, sep);
        const auto epochStr = line.substr(sep + 1);
        try {
            const auto epoch = std::stoll(epochStr);
            sync_markers[folder] = std::chrono::system_clock::from_time_t(static_cast<time_t>(epoch));
        } catch (...) {
            continue;
        }
    }
}

void FolderSyncAddIn::saveState() const {
    const auto path = stateFilePath();
    const auto parent = fs::path(path).parent_path();
    std::error_code ec;
    fs::create_directories(parent, ec);

    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) {
        throw std::runtime_error(u8"Не удалось сохранить состояние: " + path);
    }

    for (const auto &[folder, marker] : sync_markers) {
        const auto epoch = std::chrono::system_clock::to_time_t(marker);
        out << folder << '\t' << epoch << '\n';
    }
}
