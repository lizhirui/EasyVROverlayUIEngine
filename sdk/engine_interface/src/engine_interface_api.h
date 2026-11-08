#pragma once
#if defined(ENGINE_INTERFACE_BUILD)
#define ENGINE_INTERFACE_API __declspec(dllexport)
#elif defined(ENGINE_INTERFACE_STATIC)
#define ENGINE_INTERFACE_API
#else
#define ENGINE_INTERFACE_API __declspec(dllimport)
#endif