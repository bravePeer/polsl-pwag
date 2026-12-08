#include "window/window_mapping.hpp"
#include <GLFW/glfw3.h>

std::optional<InputButtonId> glfwKeyToButtonId(int glfwKey)
{
    switch(glfwKey)
    {
    using enum InputButtonId;
    case GLFW_KEY_W: 
        return W;
    case GLFW_KEY_A: 
        return A;
    case GLFW_KEY_S: 
        return S;
    case GLFW_KEY_D: 
        return D;
    case GLFW_KEY_E: 
        return E;
    case GLFW_KEY_Q: 
        return Q;
    case GLFW_KEY_ESCAPE:
        return Esc;
    case GLFW_KEY_UP:
        return Up;
    case GLFW_KEY_DOWN:
        return Down;
    case GLFW_KEY_LEFT:
        return Left;
    case GLFW_KEY_RIGHT:
        return Right;
    case GLFW_KEY_SPACE:
        return Space;
    case GLFW_KEY_PAUSE: 
        return Pause;
    default:
        return std::nullopt;
    }
}

std::optional<InputButtonId> glfwMouseButtonToButtonId(int glfwButton)
{
    switch(glfwButton)
    {
    using enum InputButtonId;
    case GLFW_MOUSE_BUTTON_LEFT: 
        return MouseLeft;
    case GLFW_MOUSE_BUTTON_RIGHT: 
        return MouseRight;
    case GLFW_MOUSE_BUTTON_MIDDLE: 
        return MouseMiddle;
    default:
        return std::nullopt;
    }
}

InputAction glfwActionToInputAction(int action)
{
    using enum InputAction;
    switch(action)
    {
    case GLFW_RELEASE:
        return Release;
    case GLFW_PRESS:
        return Press;
    case GLFW_REPEAT:
        return Repeat;
    default:
        break;
    }
    return Release;
}
