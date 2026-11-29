/*------------------------------
| File: ModuleInterface.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include <cstdint>

#if defined(_WIN32)
#define CALEDON_MODULE_API extern "C" __declspec(dllexport)
#else
#define CALEDON_MODULE_API extern "C" __attribute__((visibility("default")))
#endif

namespace CaledonEngine
{
	class Component;
	class InputActions;
	struct ComponentTypeDescriptor;

	/*---------------------------------------------------------------------------------
	| --- ModuleInterface: The contract between the engine and a game module. It  --- |
	| ---                  uses only C-compatible types and function pointers, so --- |
	| ---                  it holds across the DLL boundary                       --- |
	---------------------------------------------------------------------------------*/
	namespace ModuleInterface
	{
		inline constexpr std::uint32_t kVersion = 2;												// Version of the Host layout; bumped when it changes (2: RegisterComponent takes a describe callback)

		inline constexpr const char* kGetVersionFunctionName = "CaledonModule_GetVersion";			// Name of the function a module exports to report the kVersion it was built with
		inline constexpr const char* kRegisterFunctionName = "CaledonModule_Register";				// Name of the function a module exports to register
		inline constexpr const char* kUnregisterFunctionName = "CaledonModule_Unregister";			// Name of the function a module exports to unregister

		// Fills in a Component type's properties (with ComponentTypeBuilder). The module and the engine must
		// be built with the same compiler and the same /MD runtime, since the descriptor holds std:: types
		using DescribeFunc = void (*)(ComponentTypeDescriptor& descriptor);

		struct Host
		{
			std::uint32_t version;																	// The Host layout version (kVersion)
			void* user;																				// Opaque pointer handed back to every callback

			bool (*RegisterComponent)(void* user, const char* name, Component* (*create)(), DescribeFunc describe);	// Registers one of the module's Components (describe may be nullptr)
			void (*SetInputActions)(void* user, InputActions* pActions);							// Hands the module's InputActions to the engine
		};

		using GetVersionFunc = std::uint32_t(*)();													// Signature of a module's version function (checked before Register is called)
		using RegisterFunc = bool (*)(const Host*);													// Signature of a module's register function
		using UnregisterFunc = void (*)(const Host*);												// Signature of a module's unregister function
	}
}
