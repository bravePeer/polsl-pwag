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
#include <ranges>
#include <filesystem>

class ParserObj
{
public:
    explicit ParserObj(const std::string& path)
    : path(path)
    { }

    void parse()
    {
        parseMesh();
        parseMaterials();

        if(materialName.size() != materials.size())
        {
            throw std::runtime_error("Wrong count of materials");
        }
    }

    std::unique_ptr<ResourceMesh::ResourceMeshData> takeMesh()
    {
        auto data = std::make_unique<ResourceMesh::ResourceMeshData>();
        data->vertices = std::move(vertices);
        data->indices = std::move(indices);
        data->subMeshes = std::move(subMeshes);
        return data;
    }

    std::vector<std::pair<std::string, ResourceMaterial::ResourceMaterialData>> takeMaterials()
    {
        return std::move(materials);
    }

    const std::string& getName() const
    {
        return objName;
    }

    const std::vector<std::string>& getMaterialSlotNames() const
    {
        return materialName;
    }

private:
    std::string path;
    std::string materialsPath;

    std::string objName = "None";

    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<ResourceMesh::ResourceMeshSubMesh> subMeshes;
    std::unordered_map<std::string, uint32_t> keyToIndex;

    std::vector<glm::vec3> positions;
    std::vector<glm::vec3> normals;
    std::vector<glm::vec2> uvs;

    std::vector<std::pair<std::string, ResourceMaterial::ResourceMaterialData>> materials;
    std::vector<std::string> materialName;

    void parseLine(const std::string& line)
    {
        std::stringstream ss(line);
        std::string cmd;
        
        ss >> cmd;
        if(cmd == "mtllib")
        { /* Load material */
            std::string val;
            readValue(ss, val);
            materialsPath = (std::filesystem::path(path).parent_path() / val).string();
        }
        else if(cmd == "o")
        {
            std::string val;
            readValue(ss, val);
            objName = val;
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
            std::string val;
            readValue(ss, val);
            bool addMaterial = true;

            if(!indices.empty() && (subMeshes.size() == 1))
            {
                subMeshes.back().indicesCount = static_cast<uint32_t>(indices.size()) - subMeshes.back().indexOffset;
                auto materialSlot = static_cast<uint32_t>(materialName.size());
                subMeshes.push_back(ResourceMesh::ResourceMeshSubMesh{
                    .indexOffset = static_cast<uint32_t>(indices.size()),
                    .indicesCount = 0,
                    .materialSlot = materialSlot,
                });
            }
            else if(indices.empty())
            {
                subMeshes.back().materialSlot = static_cast<uint32_t>(materialName.size());
            }
            else
            {
                auto materialSlot = static_cast<uint32_t>(materialName.size());
                for(auto [i, matName] : materialName | std::views::enumerate)
                {
                    if(matName == val)
                    {
                        materialSlot = static_cast<uint32_t>(i);
                        addMaterial = false;
                        break;
                    }
                }

                subMeshes.back().indicesCount = static_cast<uint32_t>(indices.size()) - subMeshes.back().indexOffset;
                subMeshes.push_back(ResourceMesh::ResourceMeshSubMesh{
                    .indexOffset = static_cast<uint32_t>(indices.size()),
                    .indicesCount = 0,
                    .materialSlot = materialSlot,
                });
            }
 
            if(addMaterial)
            {
                materialName.push_back(val);
            }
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

        subMeshes.push_back(ResourceMesh::ResourceMeshSubMesh{
            .indexOffset = 0,
            .indicesCount = 0,
            .materialSlot = kDefaultMaterialIndex // Use default material
        });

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
        subMeshes.back().indicesCount = static_cast<uint32_t>(indices.size()) - subMeshes.back().indexOffset;
    }

    void parseMaterialLine(const std::string& line)
    {
        std::stringstream ss(line);
        std::string cmd;
        
        ss >> cmd;
        if(cmd == "newmtl")
        {
            std::string val;
            readValue(ss, val);
            materials.emplace_back(std::pair(val, ResourceMaterial::ResourceMaterialData()));
        }
        else if(!materials.empty())
        {
            if(cmd == "Ns")
            {
                readValue(ss, materials.back().second.colorShiness);
            }
            else if(cmd == "Ka")
            {
                std::array<float, 3> val;
                readValue(ss, val[0]);
                readValue(ss, val[1]);
                readValue(ss, val[2]);
                materials.back().second.colorAmbient = glm::vec3{val[0], val[1], val[2]};
            }
            else if(cmd == "Kd")
            {
                std::array<float, 3> val;
                readValue(ss, val[0]);
                readValue(ss, val[1]);
                readValue(ss, val[2]);
                materials.back().second.colorDiffuse = glm::vec4{val[0], val[1], val[2], 1.f};
            }
            else if(cmd == "Ks")
            {
                std::array<float, 3> val;
                readValue(ss, val[0]);
                readValue(ss, val[1]);
                readValue(ss, val[2]);
                materials.back().second.colorSpecular = glm::vec3{val[0], val[1], val[2]};
            }
            else if(cmd == "Ke")
            {
                
            }
            else if(cmd == "Ni")
            {
                
            }
            else if(cmd == "d")
            {
                
            }
            else if(cmd == "illum")
            {
                
            }
            else 
            {
                throw std::runtime_error("Command not supported! " + cmd);
            }
        }
    }

    void parseMaterials()
    {
        std::ifstream materialFile(materialsPath);
        if(!materialFile)
        {
            throw std::runtime_error("Open .mtl file error");
        }

        std::string line;
        while(std::getline(materialFile, line))
        {
            // Skip comment or empty line
            if(line.empty() || line[0] == '#')
            {
                continue;
            }

            parseMaterialLine(line);
        }

        materialFile.close();
    }
};

inline std::pair<ResourceMesh*, std::vector<ResourceMaterial*>> loadObjWithMaterials(const std::string& path, ResourceManager& resourceManager, const std::string& name = "")
{
    ParserObj parser(path);
    parser.parse();
        
    auto meshe = parser.takeMesh();
    auto materials = parser.takeMaterials();
    const auto& materialNames = parser.getMaterialSlotNames();

    std::vector<ResourceMaterial*> loadedMaterials;

    for(const auto& matName : materialNames)
    {
        auto it = std::ranges::find_if(materials, [&matName](const auto& mat){
            return matName == mat.first;
        });
        if(it == materials.end())
        {
            throw std::runtime_error(std::format( "Can not find material: {}", matName));
        }
        auto rMaterial = resourceManager.load<ResourceMaterial>(name.empty() ? parser.getName() + "_" +  it->first : name + "_" + parser.getName() + "_" + it->first, it->second);
        loadedMaterials.push_back(rMaterial.get());
    }

    auto loadedMesh = resourceManager.load<ResourceMesh>(name.empty() ? parser.getName() : name + "_" + parser.getName(), std::move(meshe));
    return std::pair(loadedMesh.get(), loadedMaterials);
}