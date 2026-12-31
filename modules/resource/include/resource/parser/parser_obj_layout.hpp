#pragma once
#include <fstream>
#include <string>
#include <stdexcept>
#include <glm/glm.hpp>
#include <vector>
#include <format>
#include <sstream>
#include "resource/parser/utils.hpp"
#include "logger/logger_log_module.hpp"

inline constexpr LogModule logParserObjLayout{"ParserObjLayout"};

/// @brief Simple parser for obj layout
/// @details Structure of obj layout file:
/// +--line number
/// 1. version0
/// 2. name id x y z path
/// 3. somename 0 0 0 0 some_path
/// ...
class ParserObjLayout
{
public:
    explicit ParserObjLayout(std::string_view path)
    : path(path)
    {
        parse();
    }

    struct ObjInfo
    {
        std::string name;
        uint32_t id;
        glm::vec3 position;
        std::string path;
    };

    enum class LayoutVersion
    {
        Unknown,
        LayoutVersion0
    };

    std::vector<ObjInfo> takeObjLayout()
    {
        return std::move(objLayout);
    }

private:
    std::string path;
    std::vector<ObjInfo> objLayout;
    LayoutVersion layoutVersion = LayoutVersion::Unknown;

    void parse()
    {
        std::ifstream file(path);
        if(!file)
        {
            throw std::runtime_error("File not exists");
        }

        readVersion(file);
        readHeader(file);

        std::string line;
        while(std::getline(file, line))
        {
            // Skip empty line
            if(line.empty())
            {
                continue;
            }

            parseLine(line);
        }

        file.close();
    }

    void readVersion(std::ifstream& file)
    {
        std::string str;
        file >> str;

        if(str == "version0")
        {
            layoutVersion = LayoutVersion::LayoutVersion0;
            return;
        }
        
        throw std::runtime_error("Version not supported!");
    }

    void readHeader(std::ifstream& file)
    {
        std::string tmp; // Ignore result
        getline(file, tmp);
        getline(file, tmp);
    }

    void parseLine(std::string& line)
    {
        std::stringstream lineStream(line);
        ObjInfo objInfo;
        lineStream >> objInfo.name;
        lineStream >> objInfo.id;
        lineStream >> objInfo.position.x;
        lineStream >> objInfo.position.y;
        lineStream >> objInfo.position.z;
        getline(lineStream >> std::ws, objInfo.path);
        objLayout.push_back(objInfo);
        logParserObjLayout.verbose(std::format( "Loaded info for obj: {}, id: {}", objInfo.name, objInfo.id));
    }
};
