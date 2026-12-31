#pragma once
#include <string>
#include <vector>

template<typename T>
void readValue(std::stringstream& ss, T& value)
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

inline void skipLine(std::fstream& file)
{
    do
    {
        char buf = 0;
        file.read(&buf, 1);
        if(buf == '\n')
        {
            return;
        }
    }while(!file.eof());
}