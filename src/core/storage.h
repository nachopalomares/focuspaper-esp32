#pragma once

#include "core/data_model.h"
#include "hal/platform_hal.h"
#include <string>
#include <vector>

namespace Storage {

AppConfig default_config();
std::vector<TaskItem> default_tasks();
std::vector<DeadlineItem> default_deadlines();
std::vector<QuoteItem> default_quotes();
AppStats default_stats();

// JSON serialization / deserialization (shared between storage files & Web API)
std::string serialize_config(const AppConfig& cfg);
std::string serialize_config_redacted(const AppConfig& cfg);
bool deserialize_config(const std::string& json, AppConfig& cfg, std::string* err_out = nullptr);
bool deserialize_config_preserve_secrets(const std::string& json, AppConfig& cfg, std::string* err_out = nullptr);

std::string serialize_tasks(const std::vector<TaskItem>& tasks);
bool deserialize_tasks(const std::string& json, std::vector<TaskItem>& tasks, std::string* err_out = nullptr);

std::string serialize_deadlines(const std::vector<DeadlineItem>& deadlines);
bool deserialize_deadlines(const std::string& json, std::vector<DeadlineItem>& deadlines, std::string* err_out = nullptr);

std::string serialize_quotes(const std::vector<QuoteItem>& quotes);
bool deserialize_quotes(const std::string& json, std::vector<QuoteItem>& quotes, std::string* err_out = nullptr);

std::string serialize_stats(const AppStats& stats);
bool deserialize_stats(const std::string& json, AppStats& stats);

// Load/Save via HAL
void load_all(IPlatformHAL& hal, AppConfig& cfg, std::vector<TaskItem>& tasks,
              std::vector<DeadlineItem>& deadlines, std::vector<QuoteItem>& quotes,
              AppStats& stats);

bool save_config(IPlatformHAL& hal, const AppConfig& cfg);
bool save_tasks(IPlatformHAL& hal, const std::vector<TaskItem>& tasks);
bool save_deadlines(IPlatformHAL& hal, const std::vector<DeadlineItem>& deadlines);
bool save_quotes(IPlatformHAL& hal, const std::vector<QuoteItem>& quotes);
bool save_stats(IPlatformHAL& hal, const AppStats& stats);

} // namespace Storage
