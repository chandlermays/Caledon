/*------------------------------
| File: ModuleSubsystem.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "Systems/Engine/ISubsystem.h"
#include "Systems/Module/DynamicLibrary.h"
#include "Systems/Module/ModuleInterface.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace CaledonEngine
{
	class ComponentRegistry;
	class EngineContext;
	class InputSubsystem;

	/*---------------------------------------------------------------------------------------------------
	| ModuleStatus
	| ------------------------------------
	| Role:
	|	Defines the initialization outcome of a dynamically loaded game module.
	|
	| Responsibility:
	|	Provides status values distinguishing between an unconfigured module, a successfully loaded
	|	and registered module, a missing module library, and a module that failed during initialization.
	|	Allows the engine and Editor to determine whether a game module is available and whether
	|	initialization encountered a failure.
	---------------------------------------------------------------------------------------------------*/
	enum class ModuleStatus
	{
		NotConfigured,																		// No module path was given (built-in Components only)
		Loaded,																				// The module loaded and registered
		Missing,																			// The module's file isn't there (e.g. not built yet)
		Failed																				// The file is there, but a step below failed
	};

	/*---------------------------------------------------------------------------------------------------
	| ModuleFailureStep
	| ------------------------------------
	| Role:
	|	Identifies the initialization stage at which a dynamically loaded game module failed.
	|
	| Responsibility:
	|	Provides failure identifiers for library loading, exported function validation, interface
	|	version verification, and module registration. Distinguishes between the individual stages
	|	of module initialization, allowing the engine to record and report the specific cause of a
	|	module loading failure.
	---------------------------------------------------------------------------------------------------*/
	enum class ModuleFailureStep
	{
		None,																				// Nothing failed
		Load,																				// The OS couldn't load the library (see osErrorCode)
		MissingExports,																		// It doesn't export the GetVersion, Register and Unregister functions
		VersionMismatch,																	// It was built against a different ModuleInterface::kVersion
		Register																			// Its Register function returned false
	};

	/*---------------------------------------------------------------------------------------------------
	| ModuleFailure
	| ------------------------------------
	| Role:
	|	Stores diagnostic information describing why a dynamically loaded game module failed to
	|	initialize.
	|
	| Responsibility:
	|	Records the initialization stage where the failure occurred, the module library path, the
	|	operating system error code when loading fails, and the version reported by the module when
	|	an interface version mismatch occurs. Provides a descriptive message for logging and Editor
	|	display, allowing module initialization failures to be inspected and communicated without
	|	relying solely on log output.
	---------------------------------------------------------------------------------------------------*/
	struct ModuleFailure
	{
		ModuleFailureStep step = ModuleFailureStep::None;									// The step that failed
		std::string path;																	// The module path that was tried
		unsigned long osErrorCode = 0;														// The OS error code (Load only; GetLastError on Windows)
		std::uint32_t moduleVersion = 0;													// The version the module reported (VersionMismatch only)
		std::string message;																// A one-line explanation for logs and the Editor
	};

	const char* ToString(ModuleStatus status) noexcept;										// Returns the status's name, for logs and the Editor

	/*---------------------------------------------------------------------------------------------------
	| ModuleSubsystem
	| ------------------------------------
	| Role:
	|	Serves as the engine's integration point for a dynamically loaded game module.
	|
	| Responsibility:
	|	Loads and validates the game module, establishes the module interface, and facilitates the
	|	registration of game Components and InputActions with the engine. Manages the module's lifecycle,
	|	including registration cleanup and library unloading, while handling load and initialization failures
	|	according to whether the module is required.
	---------------------------------------------------------------------------------------------------*/
	class ModuleSubsystem : public ISubsystem
	{
	private:
		std::string m_path;																	// The path of the game module library to load (empty = no module)
		bool m_isRequired;																	// Whether a module that doesn't load stops the engine
		DynamicLibrary m_library;															// The loaded game module library
		ModuleInterface::Host m_host;														// The callbacks the module uses to register with the engine
		ModuleInterface::UnregisterFunc m_pUnregister;										// The module's unregister function, called on teardown
		EngineContext* m_pContext;															// Non-owning pointer to the EngineContext, set in Initialize
		ComponentRegistry* m_pRegistry;														// Non-owning pointer to the ComponentRegistry the module registers into
		InputSubsystem* m_pInput;															// Non-owning pointer to the InputSubsystem that receives the module's actions
		std::vector<std::string> m_registeredComponents;									// The Component names the module registered, so they can be unregistered
		bool m_hasInputActions;																// Whether the module handed over its InputActions
		ModuleStatus m_status;																// What happened in Initialize
		ModuleFailure m_failure;															// Why the module didn't load (step None if it did)

		static bool HostRegisterComponent(void* user, const char* name,
			Component* (*create)(), ModuleInterface::DescribeFunc describe);				// Host callback: registers one of the module's Components and its properties
		
		static void HostSetInputActions(void* user, InputActions* pActions);				// Host callback: hands the module's InputActions to the InputSubsystem
		
		bool Fail(ModuleStatus status, ModuleFailureStep step, std::string message,
			unsigned long osErrorCode = 0, std::uint32_t moduleVersion = 0);				// Records a failure, tears down, and returns what Initialize should
		
		void Teardown() noexcept;															// Undoes everything the module registered and unloads it

	public:
		static constexpr std::string_view kName = "Module";									// Unique name used for registration and lookup

		explicit ModuleSubsystem(std::string modulePath, bool isRequired = true);			// Constructor
		~ModuleSubsystem() override = default;												// Destructor
		ModuleSubsystem(const ModuleSubsystem&) = delete;									// Prevent copy-construction
		ModuleSubsystem& operator=(const ModuleSubsystem&) = delete;						// Prevent copy-assignment
		ModuleSubsystem(ModuleSubsystem&&) = delete;										// Prevent move-construction
		ModuleSubsystem& operator=(ModuleSubsystem&&) = delete;								// Prevent move-assignment

		std::string_view Name() const noexcept override;									// Returns the Subsystem's name
		bool Initialize(EngineContext& context) override;									// Loads the module and lets it register with the engine
		void Shutdown() noexcept override;													// Unregisters and unloads the module

		ModuleStatus GetStatus() const noexcept;											// Returns what happened in Initialize
		const ModuleFailure& GetFailureReason() const noexcept;								// Returns why the module didn't load (step None if it did)
		const std::string& GetPath() const noexcept;										// Returns the module path
		bool IsRequired() const noexcept;													// Checks if a module that doesn't load stops the engine
	};
}