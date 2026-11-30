/*------------------------------
| File: ColliderErrorState2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include <cstdint>

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| ColliderErrorState2D
	| ------------------------------------
	| Role:
	|	Defines the error states used to report issues encountered during Collider2D shape generation
	|	or configuration validation.
	|
	| Responsibility:
	|	Provides status values distinguishing between valid collider geometry, colliders that contain
	|	no generated shapes, and colliders whose shape data has been partially filtered or removed due
	|	to invalid or degenerate geometry. Allows Collider2D to expose the outcome of shape generation
	|	and communicate geometry-related issues to systems that inspect or validate collider state.
	---------------------------------------------------------------------------------------------------*/
	enum class ColliderErrorState2D : uint8_t
	{
		None,								// No errors encountered; collider geometry and configuration are fully valid
		NoShapes,							// The collider contains no shapes or failed to generate any valid shape data
		RemovedShapes,						// One or more shapes were automatically filtered out or removed due to being invalid or degenerate
	//  InsufficientVertices?
	
		// ..expand for Caledon's capabilities
	};
}