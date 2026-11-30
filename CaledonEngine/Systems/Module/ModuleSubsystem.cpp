/*------------------------------
| File: ModuleSubsystem.cpp
| Author: Chandler Mays
------------------------------*/
#include "ModuleSubsystem.h"

#include "Systems/Engine/EngineContext.h"
#include "Systems/Engine/LoggingSubsystem.h"
#include "Systems/Input/InputSubsystem.h"
#include "Systems/Module/ComponentRegistry.h"
#include "Systems/Reflection/ComponentTypeDescriptor.h"

#include <filesystem>
#include <system_error>
#include <utility>

namespace
{
    /*----------------------------------------------------------------------------------------
    | --- DescribeLoadError: Adds a hint for the Windows load errors people actually hit --- |
    ----------------------------------------------------------------------------------------*/
    std::string DescribeLoadError(unsigned long code)
    {
        std::string text = "error " + std::to_string(code);
        switch (code)
        {
        case 126: return text + ": it, or a DLL it depends on, was not found";                  // ERROR_MOD_NOT_FOUND
        case 127: return text + ": a function it imports is missing from a DLL it depends on";   // ERROR_PROC_NOT_FOUND
        case 193: return text + ": not a valid DLL for this platform (32/64-bit mismatch?)";     // ERROR_BAD_EXE_FORMAT
        case 32:  return text + ": the file is in use by another process";                       // ERROR_SHARING_VIOLATION
        default:  return text;
        }
    }
}

/*----------------------------------------------------------------------
| --- ToString: Returns the status's name, for logs and the Editor --- |
----------------------------------------------------------------------*/
const char* CaledonEngine::ToString(ModuleStatus status) noexcept
{
    switch (status)
    {
    case ModuleStatus::NotConfigured:   return "Not Configured";
    case ModuleStatus::Loaded:          return "Loaded";
    case ModuleStatus::Missing:         return "Missing";
    case ModuleStatus::Failed:          return "Failed";
    }
    return "Unknown";
}

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*------------------------------------------------------------------------------------------------
| --- Constructor: Constructs the ModuleSubsystem. An empty path means no module; isRequired --- |
| ---              decides whether a module that doesn't load stops the engine               --- |
------------------------------------------------------------------------------------------------*/
CaledonEngine::ModuleSubsystem::ModuleSubsystem(std::string modulePath, bool isRequired)
    : m_path{ std::move(modulePath) }
    , m_isRequired{ isRequired }
    , m_host{ }
    , m_pUnregister{ nullptr }
    , m_pContext{ nullptr }
    , m_pRegistry{ nullptr }
    , m_pInput{ nullptr }
    , m_hasInputActions{ false }
    , m_status{ ModuleStatus::NotConfigured }
    , m_failure{ }
{
}

/*--------------------------------------------
| --- Name: Returns the Subsystem's name --- |
--------------------------------------------*/
std::string_view CaledonEngine::ModuleSubsystem::Name() const noexcept
{
    return kName;
}

/*-----------------------------------------------------------------------------------------------
| --- Initialize: Loads the module and lets it register with the engine. Returns false only --- |
| ---             if the engine is set up wrong, or a required module doesn't load          --- |
-----------------------------------------------------------------------------------------------*/
bool CaledonEngine::ModuleSubsystem::Initialize(EngineContext& context)
{
    m_status = ModuleStatus::NotConfigured;
    m_failure = ModuleFailure{};

    m_pContext = &context;
    m_pRegistry = context.Get<ComponentRegistry>();
    m_pInput = context.Get<InputSubsystem>();

    // A missing subsystem is a mistake in how the engine was put together, not a module problem, so it always stops the engine
    if (!m_pRegistry || !m_pInput)
    {
        CE_LOG(context, LogLevel::Error, "Module", "Needs the ComponentRegistry and Input Subsystems.");
        Teardown();
        return false;
    }

    if (m_path.empty())
    {
        CE_LOG(context, LogLevel::Display, "Module", "No game module (built-in Components only)");
        return true;
    }

    if (!m_library.Load(m_path))
    {
        // Missing means the file itself isn't there. A file that is there but won't load (a missing
        // dependency, the wrong platform, locked) is Failed, with the OS error code
        std::error_code error;
        const bool fileExists = std::filesystem::exists(m_path, error);
        const unsigned long code = m_library.GetLastError();
        return fileExists
            ? Fail(ModuleStatus::Failed, ModuleFailureStep::Load, "Could not load '" + m_path + "' (" + DescribeLoadError(code) + ")", code)
            : Fail(ModuleStatus::Missing, ModuleFailureStep::Load, "'" + m_path + "' was not found (build the module first)", code);
    }

    auto pGetVersion = m_library.GetFunction<ModuleInterface::GetVersionFunc>(ModuleInterface::kGetVersionFunctionName);
    auto pRegister = m_library.GetFunction<ModuleInterface::RegisterFunc>(ModuleInterface::kRegisterFunctionName);
    auto pUnregister = m_library.GetFunction<ModuleInterface::UnregisterFunc>(ModuleInterface::kUnregisterFunctionName);
    if (!pGetVersion || !pRegister || !pUnregister)
    {
        std::string missing;
        for (const auto& [isPresent, name] : { std::pair{ pGetVersion != nullptr, ModuleInterface::kGetVersionFunctionName },
                                               std::pair{ pRegister != nullptr, ModuleInterface::kRegisterFunctionName },
                                               std::pair{ pUnregister != nullptr, ModuleInterface::kUnregisterFunctionName } })
        {
            if (!isPresent)
                missing += (missing.empty() ? "" : ", ") + std::string{ name };
        }
        return Fail(ModuleStatus::Failed, ModuleFailureStep::MissingExports, "'" + m_path + "' doesn't export " + missing);
    }

    // Checked before Register, because a module built for another Host layout would read it wrongly
    const std::uint32_t moduleVersion = pGetVersion();
    if (moduleVersion != ModuleInterface::kVersion)
    {
        return Fail(ModuleStatus::Failed, ModuleFailureStep::VersionMismatch, "'" + m_path + "' was built for module interface version "
            + std::to_string(moduleVersion) + ", but the engine uses version " + std::to_string(ModuleInterface::kVersion) + " (rebuild the module)", 0, moduleVersion);
    }

    m_host.version = ModuleInterface::kVersion;
    m_host.user = this;
    m_host.RegisterComponent = &ModuleSubsystem::HostRegisterComponent;
    m_host.SetInputActions = &ModuleSubsystem::HostSetInputActions;

    // A module whose Register fails is expected to clean up after itself, so its Unregister isn't called;
    // Teardown still removes any Components it managed to register
    if (!pRegister(&m_host))
    {
        return Fail(ModuleStatus::Failed, ModuleFailureStep::Register, "'" + m_path + "' failed to register (its "
            + std::string{ ModuleInterface::kRegisterFunctionName } + " returned false)");
    }

    m_pUnregister = pUnregister;
    m_status = ModuleStatus::Loaded;
    CE_LOG(context, LogLevel::Display, "Module", "Loaded '" + m_path + "' (" + std::to_string(m_registeredComponents.size()) + " components)");
    return true;
}

/*------------------------------------------------------
| --- Shutdown: Unregisters and unloads the module --- |
------------------------------------------------------*/
void CaledonEngine::ModuleSubsystem::Shutdown() noexcept
{
    Teardown();
}

/*--------------------------------------------------------
| --- GetStatus: Returns what happened in Initialize --- |
--------------------------------------------------------*/
CaledonEngine::ModuleStatus CaledonEngine::ModuleSubsystem::GetStatus() const noexcept
{
    return m_status;
}

/*------------------------------------------------------------------------------------
| --- GetFailureReason: Returns why the module didn't load (step None if it did) --- |
------------------------------------------------------------------------------------*/
const CaledonEngine::ModuleFailure& CaledonEngine::ModuleSubsystem::GetFailureReason() const noexcept
{
    return m_failure;
}

/*------------------------------------------
| --- GetPath: Returns the module path --- |
------------------------------------------*/
const std::string& CaledonEngine::ModuleSubsystem::GetPath() const noexcept
{
    return m_path;
}

/*---------------------------------------------------------------------------
| --- IsRequired: Checks if a module that doesn't load stops the engine --- |
---------------------------------------------------------------------------*/
bool CaledonEngine::ModuleSubsystem::IsRequired() const noexcept
{
    return m_isRequired;
}

/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*------------------------------------------------------------------------------------------------
| --- Fail: Records why the module didn't load, logs it, and tears down whatever was set up  --- |
| ---       (partial registrations, the library). Returns what Initialize should: false only --- |
| ---       if the module is required                                                        --- |
------------------------------------------------------------------------------------------------*/
bool CaledonEngine::ModuleSubsystem::Fail(ModuleStatus status, ModuleFailureStep step, std::string message, unsigned long osErrorCode, std::uint32_t moduleVersion)
{
    m_status = status;
    m_failure.step = step;
    m_failure.path = m_path;
    m_failure.osErrorCode = osErrorCode;
    m_failure.moduleVersion = moduleVersion;
    m_failure.message = std::move(message);

    if (m_pContext)
    {
        CE_LOG(*m_pContext, m_isRequired ? LogLevel::Error : LogLevel::Warning, "Module", m_failure.message
            + (m_isRequired ? std::string{} : " - continuing without its Components"));
    }

    Teardown();
    return !m_isRequired;
}
/*--------------------------------------------------------------------------------------------
| --- HostRegisterComponent: Registers one of the module's Components and its properties --- |
--------------------------------------------------------------------------------------------*/
bool CaledonEngine::ModuleSubsystem::HostRegisterComponent(void* user, const char* name, Component* (*create)(), ModuleInterface::DescribeFunc describe)
{
    auto* self = static_cast<ModuleSubsystem*>(user);
    if (!self || !self->m_pRegistry || !name || !create)
        return false;

    ComponentTypeDescriptor descriptor;
    descriptor.name = name;
    descriptor.category = "Game";
    descriptor.create = create;

    // The module fills in the properties; its getters and setters live in the module's code, so the
    // descriptor must be unregistered (Teardown) before the library is unloaded
    if (describe)
    {
        describe(descriptor);

        // The registry key and Teardown both use 'name'. If describe() renamed the type (or swapped its create
        // function), Teardown would miss it and leave std::functions pointing into the unloaded library
        if (descriptor.name != name || descriptor.create != create)
        {
            if (self->m_pContext)
            {
                CE_LOG(*self->m_pContext, LogLevel::Warning, "Module", std::string{ "describe() for '" } + name + "' changed its name or create function; the registered values were kept");
            }
            descriptor.name = name;
            descriptor.create = create;
        }
    }

    if (!self->m_pRegistry->Register(std::move(descriptor)))
        return false;

    self->m_registeredComponents.emplace_back(name);
    return true;
}

/*------------------------------------------------------------------------------------
| --- HostSetInputActions: Hands the module's InputActions to the InputSubsystem --- |
------------------------------------------------------------------------------------*/
void CaledonEngine::ModuleSubsystem::HostSetInputActions(void* user, InputActions* pActions)
{
    auto* self = static_cast<ModuleSubsystem*>(user);
    if (!self || !self->m_pInput)
        return;

    self->m_pInput->SetInputActions(pActions);
    self->m_hasInputActions = (pActions != nullptr);
}

/*--------------------------------------------------------------------------
| --- Teardown: Undoes everything the module registered and unloads it --- |
--------------------------------------------------------------------------*/
void CaledonEngine::ModuleSubsystem::Teardown() noexcept
{
    // Unregister the container of components
    if (m_pRegistry)
    {
        for (const std::string& name : m_registeredComponents)
        {
            m_pRegistry->Unregister(name);
        }
    }
    m_registeredComponents.clear();

    // Unregister the input actions
    if (m_hasInputActions && m_pInput)
    {
        m_pInput->SetInputActions(nullptr);
    }
    m_hasInputActions = false;

    // Unregister the Host
    if (m_pUnregister)
    {
        m_pUnregister(&m_host);
    }
    m_pUnregister = nullptr;

    // Unload the Library
    m_library.Unload();

    // Clean up the references
    m_pRegistry = nullptr;
    m_pInput = nullptr;
    m_pContext = nullptr;
}
