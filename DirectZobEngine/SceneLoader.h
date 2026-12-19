#pragma once
#include <string>
#include <vector>
#include <map>
#include "Managers/ZobObjectManager.h"
#include "ZobObjects/ZobObject.h"
#include "Managers/MaterialManager.h"
#include "Managers/MeshManager.h"
#include "ZobMaterial.h"
#include "Mesh.h"
#include "Rendering/Engine.h"
#include "tinyxml.h"
#include "Types.h"

class SceneLoader
{
public:
	struct SceneSnapshot
	{
		TiXmlDocument document;
		std::map<zobId, bool> visibility;
		std::map<zobId, bool> meshVisibility;
		zobId activeCamera = 0;
	};
	
	static void							LoadPack(std::string& path, std::string& file);
	static void							SetWorkSpace(std::string path) { m_path = path; }
	static void							LoadScene(std::string &path, std::string &file, DirectZobType::sceneLoadingCallback cb, bool fromArchive = false);
	static bool							SaveScene(const std::string &path, const std::string &file);
	static bool							SaveScene();
	static bool							CanFastSave() { return m_path.length() > 0 && m_file.length() > 0; }
	static void							NewScene(std::string workspace);
	static void							UnloadScene();
	static void							Update();
	static const std::string&			GetResourcePath();
	static void							LoadZobObject(std::string& path, std::string& file);
	static void							LoadZobObject(std::string& fullPath, ZobObject* parent = NULL);
	static const int					GetNbZobObjectsInScene() { return m_nbZobObjectLoaded; }
	static const bool					LoadFromArchive() { return m_loadFromArchive; }
	static ZobObject*					LoadAsset(ZobObject* parent, const std::string& path, const std::string& file);
	static ZobObject*					LoadAsset(ZobObject* parent, TiXmlElement* node);
	static bool							CaptureSnapshot(SceneSnapshot& snapshot);
	static bool							RestoreSnapshot(SceneSnapshot& snapshot);
private:
	static void							ResetEngine();
	static bool							LoadSceneInternalFromArchive();
	static bool							LoadSceneInternalFromFiles();
	static void							ParseXml(TiXmlDocument* doc, bool notify = true);
	static bool							BuildSceneDocument(TiXmlDocument& doc);
	//static void							LoadMesh(TiXmlElement* node);
	static ZobObject*					LoadZobObject(TiXmlElement* node, ZobObject* parent, bool bRegenerateGuid);
	static bool							SaveZobObjectRecusrive(TiXmlNode* node, ZobObject* z);
	static std::string					m_path;
	static std::string					m_file;
	static std::vector<Mesh*>			m_meshes;
	static std::string					m_nextScenePath;
	static std::string					m_nextSceneName;
	static bool							m_loadNextScene;
	static int							m_nbZobObjectLoaded;
	static bool							m_loadFromArchive;
	static bool							m_nextLoadFromArchive;
	static std::string					m_mountedPackPath;
	static DirectZobType::sceneLoadingCallback			m_onSceneLoading;
};
