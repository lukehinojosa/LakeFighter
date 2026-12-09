#include "Credits.h"

#include <exception>
#include <stdexcept>
#include <utility>

#include <yaml-cpp/yaml.h>

std::string loadCredits(const std::string& path, std::vector<CreditLine>& out)
{
    try
    {
        YAML::Node root = YAML::LoadFile(path);
        std::vector<CreditLine> loaded;
        for (const auto& section : root["credits"])
        {
            if (!loaded.empty())
            {
                loaded.push_back({});
            }
            loaded.push_back({ section["heading"].as<std::string>(), true });
            for (const auto& line : section["lines"])
            {
                loaded.push_back({ line.as<std::string>(), false });
            }
        }
        if (loaded.empty())
        {
            throw std::runtime_error("no credits");
        }
        out = std::move(loaded);
        return "";
    }
    catch (const std::exception& e)
    {
        return path + ": " + e.what();
    }
}
