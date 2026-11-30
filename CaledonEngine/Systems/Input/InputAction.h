/*------------------------------
| File: InputAction.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Input.h"

#include <string>
#include <vector>
#include <functional>

namespace CaledonEngine
{
	class InputAction;

	/*--------------------------------------------------------------------------
	| --- ActionPhase: The stage of an action that a callback is fired for --- |
	--------------------------------------------------------------------------*/
	enum class ActionPhase
	{
		kStarted,													// The action began (a control left its default value)
		kPerformed,													// The action triggered
		kCanceled													// The action ended (the control returned to its default value)
	};

	/*-------------------------------------------------------------------------------------------
	| --- ActionType: Specifies whether an input action responds to values or button states --- |
	-------------------------------------------------------------------------------------------*/
	enum class ActionType
	{
		kValue,														// Responds to value changes
		kButton														// Responds to button presses/releases
	};

	/*-------------------------------------------------------------------------------
	| --- ControlType: Identifies the kind of conhtrol an input actiopn accepts --- |
	-------------------------------------------------------------------------------*/
	enum class ControlType
	{
		kAny,														// Responds to any control type
		kAxis,														// Responds to axis controls
		kVector2													// Responds to 2D vector controls
	};

	/*--------------------------------------------------------------------------------------
	| --- InputBinding: Associates an input action with a keyboard key or mouse button --- |
	--------------------------------------------------------------------------------------*/
	struct InputBinding
	{
		KeyCode m_keyCode;											// Key code for keyboard input
		MouseCode m_mouseCode;										// Mouse code for mouse input
		bool m_isMouseButton;										// Flag to indicate if this binding is for a mouse button

		explicit InputBinding(KeyCode key);							// KeyCode Constructor
		explicit InputBinding(MouseCode mouse);						// MouseCode Constructor
	};

	/*-------------------------------------------------------------------------------------------------
	| --- CompositeBinding: Combines positive and negative input bindings for directional control --- |
	-------------------------------------------------------------------------------------------------*/
	struct CompositeBinding
	{
		std::vector<InputBinding> m_positiveBindings;				// Bindings for positive direction
		std::vector<InputBinding> m_negativeBindings;				// Bindings for negative direction
	};

	/*----------------------------------------------------------------
	| --- Context: What a callback receives when an action fires --- |
	----------------------------------------------------------------*/
	struct Context
	{
		InputAction* m_pAction;										// The action that fired the callback
		ActionPhase m_phase;										// The phase the action is in
		float m_value;												// The action's current value
	};

	using ActionCallback = std::function<void(const Context&)>;		// Function called when an action fires

	/*-----------------------------------------------------------------------------------------------
	| --- CallbackDelegate: stores the bound target object instance and the executable callback --- |
	-----------------------------------------------------------------------------------------------*/
	struct CallbackDelegate
	{
		void* m_pTargetInstance{ nullptr };							// The object the callback is bound to (used to unsubscribe it)
		ActionCallback m_callback;									// The function to call
	};

	/*---------------------------------------------------------------------------------------------------
	| InputAction
	| ------------------------------------
	| Role:
	|	Represents a named, configurable input action that maps one or more physical controls to an
	|	action the game can respond to.
	|
	| Responsibility:
	|	Defines an action's type, control type, bindings, and activation behavior. Evaluates input values
	|	to determine action state transitions and notifies subscribers through started, performed,
	|	canceled, and value-change callbacks.
	|
	|	Action Types:
	|	1. Value: Starts and performs when a control moves away from its default value, performs on
	|	   subsequent value changes, and cancels when it returns to its default value. Optionally checks
	|	   the current control value when enabled.
	|
	|	2. Button: Starts when a button is pressed and performs when the press threshold is reached.
	|	   Cancels when the button falls below the release threshold. Supports an initial state check
	|	   for controls that are already actuated when enabled.
	---------------------------------------------------------------------------------------------------*/

// Methods to add...
// AddInteraction() - adds an interaction to the action (eg. Hold, Tap, etc.).

	class InputAction
	{
	private:
		std::string m_name;																						// The name of the input action
		ActionType m_actionType;																				// The action type of the input action
		ControlType m_controlType;																				// The control type for the input action
		bool m_initialStateCheck;																				// Flag for initial state check
		bool m_isEnabled;																						// Flag to indicate if the action is enabled
		bool m_wasActive;																						// Flag to indicate if the action was previously active

		std::vector<InputBinding> m_inputBindings;																// The list of input bindings
		std::vector<CompositeBinding> m_compositeBindings;														// The list of composite bindings

		std::vector<CallbackDelegate> m_onStartedCallbacks;														// Callbacks for when the action starts
		std::vector<CallbackDelegate> m_onPerformedCallbacks;													// Callbacks for when the action performs
		std::vector<CallbackDelegate> m_onCanceledCallbacks;													// Callbacks for when the action cancels
		std::vector<CallbackDelegate> m_onValueCallbacks;														// Callbacks for when the action value changes

		void InvokeCallbacks(const std::vector<CallbackDelegate>& callbacks, const Context& context);			// Invokes every callback in the given list
		void InvokeStartedCallbacks(const Context& context);													// Invokes all registered started callbacks
		void InvokePerformedCallbacks(const Context& context);													// Invokes all registered performed callbacks
		void InvokeCanceledCallbacks(const Context& context);													// Invokes all registered canceled callbacks
		void InvokeValueCallbacks(const Context& context);														// Invokes all registered value callbacks

	public:
		explicit InputAction(const std::string& name, ActionType type = ActionType::kButton);					// Constructor
		~InputAction() = default;																				// Destructor
		InputAction(const InputAction&) = delete;																// Prevent copy-construction
		InputAction& operator=(const InputAction&) = delete;													// Prevent copy-assignment
		InputAction(InputAction&&) = delete;																	// Prevent move-construction
		InputAction& operator=(InputAction&&) = delete;															// Prevent move-assignment

		void SetActionType(ActionType type);																	// Sets the action type of an input action
		void SetControlType(ControlType type);																	// Sets the control type of an input action
		void SetInitialStateCheck(bool flag);																	// Sets the initial state check flag

		void AddBinding(KeyCode key);																			// Adds an input binding to a keyboard input action
		void AddBinding(MouseCode mouse);																		// Adds an input binding to a mouse input action
		void RemoveBinding(KeyCode key);																		// Removes an input binding from a keyboard input action
		void RemoveBinding(MouseCode mouse);																	// Removes an input binding from a mouse input action
		void ClearBindings();																					// Clears all input bindings from the action

		void AddPositiveBinding(KeyCode key);																	// Adds a positive keyboard binding to a composite binding
		void AddNegativeBinding(KeyCode key);																	// Adds a negative keyboard binding to a composite binding
		void AddPositiveBinding(MouseCode mouse);																// Adds a positive mouse binding to a composite binding
		void AddNegativeBinding(MouseCode mouse);																// Adds a negative mouse binding to a composite binding

		/*-----------------------------------------------------------------
		| --- OnStarted: Binds a member function to the started phase --- |
		-----------------------------------------------------------------*/
		template <typename T>
		void OnStarted(T* pInstance, void (T::* pMemberFunc)(const Context&))
		{
			m_onStartedCallbacks.push_back({ pInstance, [pInstance, pMemberFunc](const Context& ctx) { (pInstance->*pMemberFunc)(ctx); } });
		}

		/*---------------------------------------------------------------------
		| --- OnPerformed: Binds a member function to the performed phase --- |
		---------------------------------------------------------------------*/
		template <typename T>
		void OnPerformed(T* pInstance, void (T::* pMemberFunc)(const Context&))
		{
			m_onPerformedCallbacks.push_back({ pInstance, [pInstance, pMemberFunc](const Context& ctx) { (pInstance->*pMemberFunc)(ctx); } });
		}

		/*-------------------------------------------------------------------
		| --- OnCanceled: Binds a member function to the canceled phase --- |
		-------------------------------------------------------------------*/
		template <typename T>
		void OnCanceled(T* pInstance, void (T::* pMemberFunc)(const Context&))
		{
			m_onCanceledCallbacks.push_back({ pInstance, [pInstance, pMemberFunc](const Context& ctx) { (pInstance->*pMemberFunc)(ctx); } });
		}

		/*-----------------------------------------------------------
		| --- OnValue: Binds a member function to value changes --- |
		-----------------------------------------------------------*/
		template <typename T>
		void OnValue(T* pInstance, void (T::* pMemberFunc)(const Context&))
		{
			m_onValueCallbacks.push_back({ pInstance, [pInstance, pMemberFunc](const Context& ctx) { (pInstance->*pMemberFunc)(ctx); } });
		}

		/*-----------------------------------------------------------
		| --- OnValue: Binds a member function to value changes --- |
		-----------------------------------------------------------*/
		template <typename T>
		void OnValue(T* pInstance, void (T::* pMemberFunc)(float))
		{
			m_onValueCallbacks.push_back({ pInstance, [pInstance, pMemberFunc](const Context& ctx) { (pInstance->*pMemberFunc)(ctx.m_value); } });
		}

		void Unsubscribe(void* pInstance);																		// Unsubscribes all callbacks bound to a specific object instance pointer
		void Process(float value);																				// Evaluates action state transitions and fires callbacks

		const std::string& GetName() const;																		// Returns the name of the input action
		ActionType GetActionType() const;																		// Returns the action type of the input action
		ControlType GetControlType() const;																		// Returns the control type of the input action
		bool GetInitialStateCheck() const;																		// Returns the initial state check flag
		bool IsEnabled() const;																					// Returns whether the action is enabled
		const std::vector<InputBinding>& GetInputBindings() const;												// Returns the input bindings
		const std::vector<CompositeBinding>& GetCompositeBindings() const;										// Returns the composite bindings
	};
}