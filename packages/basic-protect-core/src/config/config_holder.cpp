#include "config/config_holder.h"

#include "config/config_parser.h"

#include <fstream>
#include <iterator>
#include <system_error>

namespace basic_protect {

ConfigHolder::ConfigHolder(std::filesystem::path file) : file_(std::move(file)) {}

ConfigReport ConfigHolder::read(PluginConfig &into) const
{
    ConfigReport report;
    std::error_code error;
    if (!std::filesystem::exists(file_, error)) {
        std::filesystem::create_directories(file_.parent_path(), error);
        std::ofstream fresh(file_, std::ios::binary);
        fresh << defaultConfigText();
        if (!fresh.good()) {
            report.error = "Cannot create " + file_.string() + ".";
            return report;
        }
    }
    std::ifstream stream(file_, std::ios::binary);
    if (!stream) {
        report.error = "Cannot read " + file_.string() + ".";
        return report;
    }
    const std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());

    ConfigResult parsed = parseConfig(text);
    if (!parsed.ok()) {
        report.error = parsed.error;
        return report;
    }
    into = std::move(parsed.config);
    report.warnings = std::move(parsed.warnings);
    return report;
}

void ConfigHolder::apply(PluginConfig config)
{
    config_ = std::move(config);
    filter_ = RecordFilter(config_.filters);
}

ConfigReport ConfigHolder::load()
{
    PluginConfig wanted;
    ConfigReport report = read(wanted);
    if (report.ok()) {
        apply(std::move(wanted));
    }
    return report;
}

ConfigReport ConfigHolder::reload()
{
    PluginConfig wanted;
    ConfigReport report = read(wanted);
    if (report.ok()) {
        report.restart_needed = optionsNeedingRestart(config_, wanted);
        apply(withRestartOptionsKept(config_, std::move(wanted)));
    }
    return report;
}

} // namespace basic_protect
