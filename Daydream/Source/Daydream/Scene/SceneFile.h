#pragma once

#include "ComponentList.h"
#include "Scene.h"
#include "Base/Data/DataValue.h"

namespace Daydream
{
	// Turns a scene into data and back. DataFile.h writes the data to a file.
	//
	//   {
	//     "version": 1,
	//     "name": "MainScene",
	//     "entities": [
	//       { "id": "5f0c1d9ab37e4821", "name": "Sun", "parent": "c27714e08b5da390", "components": { "DirectionalLight": { "intensity": 100 } } }
	//     ]
	//   }
	//
	// The names of components and fields are those of ComponentList::Add and GetFields. Changing one breaks the files that have it.
	// What is not in GetFields is not saved.

	DataValue WriteScene(const Scene& _scene, const ComponentList& _components);
	// On failure returns false, _outScene stays as it was and _outError says what is wrong and where: "entities[3].components.Sky.intensity must be a number".
	bool ReadScene(const DataValue& _data, const ComponentList& _components, Scene& _outScene, String& _outError);

	// One entity, like { "id": "5f0c1d9ab37e4821", "name": "Sun", "components": { ... } }. Its place is not in it: see GetParent and GetSiblingIndex.
	DataValue WriteEntity(const Scene& _scene, Entity _entity, const ComponentList& _components);
	// Makes the entity with this ID exactly like _data: components that are not in _data are removed, and those that are the same are not touched.
	// If the scene has no such entity, it is created at the end of the top level. On failure nothing changes.
	bool ReadEntity(const DataValue& _data, const ComponentList& _components, Scene& _scene, String& _outError);

	// One component, like { "intensity": 100, "color": [1, 1, 1] }. The entity must have it.
	DataValue WriteComponent(const DreamECS::EntityStore& _store, Entity _entity, const ComponentType& _type);
	// Adds the component or replaces the one the entity has. Fields that are not in _data get their default values. On failure nothing changes.
	bool ReadComponent(const DataValue& _data, const ComponentType& _type, DreamECS::EntityStore& _store, Entity _entity, String& _outError);

	// The value of one field. On failure it stays as it was. The min and max of the field are not checked.
	DataValue WriteField(const Field& _field);
	bool ReadField(const DataValue& _data, const Field& _field, String& _outError);
}
