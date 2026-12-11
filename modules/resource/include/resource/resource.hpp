#pragma once
#include <string>

class Resource
{
public:
    enum class State
    {
        NotLoaded,
        Loaded,
        Released,
    };

    explicit Resource(const std::string& nameId)
    : nameId(nameId)
    { }

    virtual ~Resource() = default;

    virtual std::string_view getResourceTypeName() const
    {
        return "Resource";
    }

    bool load()
    {
        if(state != State::NotLoaded)
        {
            return false;
        }

        if(doLoad())
        {
            state = State::Loaded;
            return true;
        }

        return false;
    }

    void unload();

    bool isLoaded() const
    {
        return state == State::Loaded;
    }

    std::string getNameId() const
    {
        return nameId;
    }

private:
    std::string nameId;
    State state = State::NotLoaded;

    virtual bool doLoad() = 0;

    virtual void doUnload() = 0;
};