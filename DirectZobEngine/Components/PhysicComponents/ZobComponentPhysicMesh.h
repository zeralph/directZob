#pragma once

#undef min
#undef max
#undef None

#include "ZobComponentPhysicShape.h"
#include <reactphysics3d/reactphysics3d.h>
#include <string>
#include <vector>

class ZobComponentPhysicMesh : public ZobComponentPhysicShape
{
	friend class ZobComponentFactory;
	public:
								~ZobComponentPhysicMesh() override;
		void					Init(DirectZobType::sceneLoadingCallback cb) override;
		void					EditorUpdate(bool isPlaying) override;

	private:	
								ZobComponentPhysicMesh(ZobObject* zobObject);
		bool					LoadMeshInternal();
		void					RemoveCollider() override;

		Mesh*									m_mesh;
		float*									m_concaveMeshVertices = nullptr;
		uint*									m_concaveMeshIndices = nullptr;
		int										m_concaveMeshNbTriangles;
		ZobFilePath								m_convexMeshPath;
		reactphysics3d::TriangleVertexArray*	m_triangleVertexArray = nullptr;
		reactphysics3d::TriangleMesh*			m_triangleMesh = nullptr;
		reactphysics3d::ConcaveMeshShape*		m_concaveMeshShape = nullptr;

};