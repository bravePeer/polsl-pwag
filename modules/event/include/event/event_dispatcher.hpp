#pragma once
#include "event/event.hpp"

class EventDispatcher
{
public:
    EventDispatcher(const Event& eventToDispatch)
    : eventToDispatch(eventToDispatch)
    { }

    /// @brief Dispatch event
    /// @tparam T Event type class, eg. EventMyEvent 
    /// @tparam F Callback structure, leave empty - compiler will know
    /// @param fun Callback function eg. [this](const EventMyEvent& event){  Code to execute  }
    /// @return True if successfully dispach an event, otherwise false
    template<typename T, typename F>
    bool dispatch(const F& fun)
    {
        if(eventToDispatch.getType() == T::getStaticType())
        {
            fun(static_cast<const T&>(eventToDispatch));
            return true;
        }
        return false;
    }

private:
    const Event& eventToDispatch;
};