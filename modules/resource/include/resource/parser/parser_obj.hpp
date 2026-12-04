#pragma once
#include "resource/resource_manager.hpp"
#include "resource/resource_texture.hpp"
#include "resource/resource_material.hpp"
#include "resource/resource_mesh.hpp"
#include "resource/vertex.hpp"
#include <string>
#include <fstream>
#include <sstream>
#include <array>
#include <vector>
#include <stdexcept>
#include <glm/glm.hpp>
#include <unordered_map>
#include <memory>

class ParserObj
{
public:
    explicit ParserObj(const std::string& path)
    : path(path)
    { }

    void parse()
    {
        parseMesh();
        
    }

    std::unique_ptr<ResourceMesh::ResourceMeshData> takeMesh()
    {
        auto data = std::make_unique<ResourceMesh::ResourceMeshData>();
        data->vertices = std::move(vertices);
        data->indices = std::move(indices);
        return data;
    }

private:
    std::string path;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::unordered_map<std::string, uint32_t> keyToIndex;

    std::vector<glm::vec3> positions;
    std::vector<glm::vec3> normals;
    std::vector<glm::vec2> uvs;

    void parseLine(const std::string& line)
    {
        std::stringstream ss(line);
        std::string cmd;
        
        ss >> cmd;
        if(cmd == "mtllib")
        { /* Load material */

        }
        else if(cmd == "o")
        {

        }
        else if(cmd == "v")
        {
            std::array<float, 3> postion;
            readValue(ss, postion[0]);
            readValue(ss, postion[1]);
            readValue(ss, postion[2]);
            positions.push_back({postion[0], postion[1], postion[2]});
        }
        else if(cmd == "vn")
        {
            std::array<float, 3> normal;
            readValue(ss, normal[0]);
            readValue(ss, normal[1]);
            readValue(ss, normal[2]);
            normals.push_back({normal[0], normal[1], normal[2]});
        }
        else if(cmd == "vt")
        {
            std::array<float, 2> uv;
            readValue(ss, uv[0]);
            readValue(ss, uv[1]);
            uvs.push_back({uv[0], uv[1]});
        }
        else if(cmd == "s")
        {
            // Ignore
        }
        else if(cmd == "usemtl")
        {

        }
        else if(cmd == "f")
        {
            for (uint32_t i = 0; i < 3; i++)
            {
                std::string str;
                readValue(ss, str);
                auto it = keyToIndex.find(str);
                if(it != keyToIndex.end())
                { /* Vertex exists */
                    uint32_t index = (*it).second;
                    indices.push_back(index);
                }
                else
                { /* Vertex not exists */
                    auto values = split<int32_t>(str, '/');
                    if(values.size() != 3)
                    {
                        throw std::runtime_error("Parser error!");
                    }
                    
                    uint32_t position = values[0] - 1;
                    uint32_t uv = values[1] - 1;
                    uint32_t normal = values[2] - 1;
                    
                    Vertex vertex = {
                        .pos = positions.at(position),
                        /// @todo Add normal
                        // .normal = normals.at(normal),
                        .color = {1.f, 0.f, 0.5f},
                        .texCoord = uvs.at(uv)
                    };
                    
                    auto newIndex = static_cast<uint32_t>(vertices.size());
                    keyToIndex[str] = newIndex;
                    indices.push_back(newIndex);
                    vertices.push_back(vertex);
                }
            }
        }
        else 
        {
            throw std::runtime_error("Command not supported! " + cmd);
        }
    }

    template<typename T>
    void readValue(std::stringstream& ss, T& value) const
    {
        if(!(ss >> value))
        {
            throw std::runtime_error("Parser error!");
        }
    }

    template<typename T>
    std::vector<T> split(const std::string& str, char sep)
    {
        std::vector<T> result;
        std::size_t start = 0;
        std::size_t pos;
        while((pos = str.find(sep, start)) != std::string::npos)
        {
            if constexpr (std::is_same_v<T, std::string>)
            {
                result.push_back(str.substr(start, pos - start));
            }
            else
            {
                std::string valStr = str.substr(start, pos - start);
                std::stringstream ss(valStr);
                T val;
                readValue(ss, val);
                result.push_back(val);
            }
            start = pos + 1;
        }

        if constexpr (std::is_same_v<T, std::string>)
        {
            result.push_back(str.substr(start));
        }
        else
        {
            std::string valStr = str.substr(start);
            std::stringstream ss(valStr);
            T val;
            readValue(ss, val);
            result.push_back(val);
        }

        return result;
    }

    void parseMesh()
    {
        std::ifstream objFile(path);
        if(!objFile)
        {
            throw std::runtime_error("Open .obj file error");
        }

        std::string line;
        while(std::getline(objFile, line))
        {
            // Skip comment or empty line
            if(line.empty() || line[0] == '#')
            {
                continue;
            }

            parseLine(line);
        }

        objFile.close();
    }

    void parseMaterial(std::string path)
    {

    }
};

inline ResourceHandle<ResourceMesh> loadObj(const std::string& path, ResourceManager& resourceManager, const std::string& name = "")
{
    ParserObj parser(path);
    parser.parse();
    if(name == "")
    {
        return resourceManager.load<ResourceMesh>(path, parser.takeMesh());
    }
    return resourceManager.load<ResourceMesh>(name, parser.takeMesh());
}