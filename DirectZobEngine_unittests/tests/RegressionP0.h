#pragma once

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <gtest/gtest.h>
#include "lodepng.h"
#include "../../DirectZobEngine/DirectZob.h"
#include "../../DirectZobEngine/SceneLoader.h"
#include "../../DirectZobEngine/Managers/CameraManager.h"
#include "../../DirectZobEngine/Managers/LightManager.h"
#include "../../DirectZobEngine/Managers/MeshManager.h"
#include "../../DirectZobEngine/ZobPhysic/ZobPhysicsEngine.h"
#include "../../DirectZobEngine/ZobPhysic/ZobPhysicComponent.h"

class RegressionP0 : public ::testing::Test
{
protected:
	void SetUp() override
	{
		SceneLoader::NewScene("resources/");
		auto base = std::filesystem::temp_directory_path();
		auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
		for (int i = 0; i < 100; ++i)
		{
			auto candidate = base / ("directzob-p0-" + std::to_string(stamp) + "-" + std::to_string(i));
			if (std::filesystem::create_directory(candidate))
			{
				directory = candidate;
				break;
			}
		}
		ASSERT_FALSE(directory.empty());
		const std::filesystem::path fixtures = "DirectZobEngine_unittests/fixtures/p0";
		for (const char* name : { "scene.dzs", "triangle.obj", "triangle.mtl" })
		{
			std::filesystem::copy_file(fixtures / name, directory / name);
		}
		const std::vector<unsigned char> pixel = { 255, 0, 0, 255 };
		ASSERT_EQ(0u, lodepng::encode((directory / "pixel.png").string(), pixel, 1, 1));
	}

	void TearDown() override
	{
		DirectZob::GetInstance()->StopPhysic(true);
		SceneLoader::NewScene("resources/");
		if (!directory.empty())
		{
			std::error_code error;
			std::filesystem::remove_all(directory, error);
			EXPECT_FALSE(error) << error.message();
		}
	}

	std::string Path() const
	{
		return directory.generic_string() + "/";
	}

	void Load(const std::string& filename)
	{
		std::string path = Path();
		std::string file = filename;
		SceneLoader::LoadScene(path, file, nullptr);
		SceneLoader::Update();
	}

	ZobObjectManager* Objects() const
	{
		return DirectZob::GetInstance()->GetZobObjectManager();
	}

	std::filesystem::path directory;
};

static int p0SceneLoadedCallbacks = 0;

static void CountP0SceneLoaded()
{
	++p0SceneLoadedCallbacks;
}

TEST(ZobEntity, RegeneratePreservesSceneTypeAndSubtype)
{
	for (const zobId id : { 4002000001ULL, 4003000001ULL, 4004000001ULL })
	{
		const zobId regenerated = ZobEntity::Regenerate(id);
		EXPECT_EQ(ZobEntity::GetType(regenerated), ZobEntity::GetType(id));
		EXPECT_EQ(ZobEntity::GetSubType(regenerated), ZobEntity::GetSubType(id));
	}
}

TEST_F(RegressionP0, LoadSceneWithHierarchyMeshCameraAndLight)
{
	Load("scene.dzs");
	auto* parent = Objects()->GetZobObject("Parent");
	ASSERT_NE(parent, nullptr);
	EXPECT_EQ(parent->GetIdValue(), 4002000001ULL);
	EXPECT_EQ(parent->GetLocalPosition(), ZobVector3(1, 2, 3));
	auto* child = Objects()->GetZobObject("Parent/Child");
	ASSERT_NE(child, nullptr);
	EXPECT_EQ(child->GetParent(), parent);
	EXPECT_EQ(child->GetWorldPosition(), ZobVector3(3, 2, 3));
	auto* meshComponent = parent->GetComponent<ZobComponentMesh>();
	ASSERT_NE(meshComponent, nullptr);
	const Mesh* mesh = meshComponent->GetMesh();
	ASSERT_NE(mesh, nullptr);
	EXPECT_EQ(mesh->GetNbVertices(), 3u);
	EXPECT_EQ(mesh->GetNbNormals(), 1u);
	EXPECT_EQ(mesh->GetNbUvs(), 3u);
	ASSERT_EQ(mesh->GetNbTriangles(), 1u);
	const ZobMaterial* material = mesh->GetTriangles()->at(0).material;
	ASSERT_NE(material, nullptr);
	EXPECT_EQ(material->GetName(), "triangle.surface");
	ASSERT_NE(material->GetDiffuseTexture(), nullptr);
	EXPECT_EQ(material->GetDiffuseTexture()->GetWidth(), 1u);
	EXPECT_EQ(material->GetDiffuseTexture()->GetHeight(), 1u);
	auto* camera = DirectZob::GetInstance()->GetCameraManager()->GetCurrentCamera();
	ASSERT_NE(camera, nullptr);
	EXPECT_EQ(camera->GetName(), "SceneCamera");
	EXPECT_FLOAT_EQ(camera->GetFov(), 60.0f);
	auto* light = DirectZob::GetInstance()->GetLightManager()->GetLight("SceneLight");
	ASSERT_NE(light, nullptr);
	EXPECT_EQ(light->GetType(), Light::eLightType_point);
	EXPECT_FLOAT_EQ(light->GetIntensity(), 2.0f);
}

TEST_F(RegressionP0, SceneSaveAndReloadPreservesHierarchyAndResources)
{
	Load("scene.dzs");
	auto* parent = Objects()->GetZobObject("Parent");
	ASSERT_NE(parent, nullptr);
	parent->SetLocalPosition(4, 5, 6);
	std::string path = Path();
	std::string file = "saved.dzs";
	SceneLoader::SaveScene(path, file);
	ASSERT_TRUE(std::filesystem::is_regular_file(directory / file));
	Load(file);
	parent = Objects()->GetZobObject("Parent");
	ASSERT_NE(parent, nullptr);
	EXPECT_EQ(parent->GetIdValue(), 4002000001ULL);
	EXPECT_EQ(parent->GetLocalPosition(), ZobVector3(4, 5, 6));
	auto* child = Objects()->GetZobObject("Parent/Child");
	ASSERT_NE(child, nullptr);
	EXPECT_EQ(child->GetIdValue(), 4002000002ULL);
	EXPECT_EQ(child->GetParent(), parent);
	EXPECT_EQ(child->GetLocalPosition(), ZobVector3(2, 0, 0));
	auto* mesh = parent->GetComponent<ZobComponentMesh>();
	ASSERT_NE(mesh, nullptr);
	ASSERT_NE(mesh->GetMesh(), nullptr);
	EXPECT_EQ(mesh->GetMesh()->GetNbTriangles(), 1u);
	ASSERT_NE(mesh->GetMesh()->GetTriangles()->at(0).material, nullptr);
	ASSERT_NE(mesh->GetMesh()->GetTriangles()->at(0).material->GetDiffuseTexture(), nullptr);
	ASSERT_NE(DirectZob::GetInstance()->GetCameraManager()->GetCurrentCamera(), nullptr);
	EXPECT_EQ(DirectZob::GetInstance()->GetCameraManager()->GetCurrentCamera()->GetName(), "SceneCamera");
	EXPECT_FLOAT_EQ(DirectZob::GetInstance()->GetCameraManager()->GetCurrentCamera()->GetFov(), 60.0f);
	ASSERT_NE(DirectZob::GetInstance()->GetLightManager()->GetLight("SceneLight"), nullptr);
	EXPECT_FLOAT_EQ(DirectZob::GetInstance()->GetLightManager()->GetLight("SceneLight")->GetIntensity(), 2.0f);
}

TEST_F(RegressionP0, SceneUnloadAndReloadClearsManagersAndColliders)
{
	for (int pass = 0; pass < 2; ++pass)
	{
		Load("scene.dzs");
		for (const char* name : { "Parent", "Parent/Child", "Parent/Capsule" })
		{
			auto* object = Objects()->GetZobObject(name);
			ASSERT_NE(object, nullptr) << name;
			auto* body = object->GetPhysicComponentNoConst()->GetRigidBody();
			ASSERT_EQ(body->getNbColliders(), 1u) << name;
			auto* collider = body->getCollider(0);
			object->Init(nullptr);
			EXPECT_EQ(body->getNbColliders(), 1u) << name;
			EXPECT_EQ(body->getCollider(0), collider) << name;
		}
		SceneLoader::UnloadScene();
		EXPECT_EQ(Objects()->GetZobObject("Parent"), nullptr);
		EXPECT_EQ(DirectZob::GetInstance()->GetMaterialManager()->GetNbMaterials(), 0);
		EXPECT_TRUE(DirectZob::GetInstance()->GetCameraManager()->GetCameras()->empty());
		EXPECT_TRUE(DirectZob::GetInstance()->GetLightManager()->GetLights()->empty());
		EXPECT_EQ(DirectZob::GetInstance()->GetPhysicsEngine()->GetWorld()->getNbRigidBodies(), 1u);
	}
}

TEST_F(RegressionP0, LoadingAnotherSceneReplacesPreviousScene)
{
	{
		std::ofstream emptyScene(directory / "empty.dzs");
		ASSERT_TRUE(emptyScene.is_open());
		emptyScene << "<Scene><Globals /></Scene>";
		ASSERT_TRUE(emptyScene.good());
	}
	Load("scene.dzs");
	ASSERT_NE(Objects()->GetZobObject("Parent"), nullptr);
	Load("empty.dzs");
	EXPECT_EQ(Objects()->GetZobObject("Parent"), nullptr);
	EXPECT_EQ(DirectZob::GetInstance()->GetCameraManager()->GetCurrentCamera(), nullptr);
	EXPECT_TRUE(DirectZob::GetInstance()->GetLightManager()->GetLights()->empty());
	EXPECT_EQ(DirectZob::GetInstance()->GetMaterialManager()->GetNbMaterials(), 0);
	Load("scene.dzs");
	EXPECT_NE(Objects()->GetZobObject("Parent/Child"), nullptr);
	EXPECT_NE(DirectZob::GetInstance()->GetCameraManager()->GetCurrentCamera(), nullptr);
}

TEST_F(RegressionP0, LoadDiskSceneAfterPack)
{
	std::string packPath = std::filesystem::absolute("DirectZobEngine_unittests/fixtures/p0").generic_string() + "/";
	std::string packFile = "archive.dzp";
	SceneLoader::LoadPack(packPath, packFile);
	SceneLoader::Update();
	ASSERT_TRUE(SceneLoader::LoadFromArchive());
	ASSERT_NE(Objects()->GetZobObject("ArchivedObject"), nullptr);

	std::string archivePath;
	std::string archiveScene = "archive.dzs";
	SceneLoader::LoadScene(archivePath, archiveScene, nullptr, true);
	SceneLoader::Update();
	ASSERT_TRUE(SceneLoader::LoadFromArchive());
	ASSERT_NE(Objects()->GetZobObject("ArchivedObject"), nullptr);

	std::string path = Path();
	std::string file = "scene.dzs";
	SceneLoader::LoadScene(path, file, nullptr);
	SceneLoader::Update();
	EXPECT_FALSE(SceneLoader::LoadFromArchive());
	EXPECT_EQ(Objects()->GetZobObject("ArchivedObject"), nullptr);
	EXPECT_NE(Objects()->GetZobObject("Parent/Child"), nullptr);

	SceneLoader::LoadPack(packPath, packFile);
	SceneLoader::Update();
	ASSERT_TRUE(SceneLoader::LoadFromArchive());
	SceneLoader::NewScene(path);
	EXPECT_FALSE(SceneLoader::LoadFromArchive());
	EXPECT_EQ(Objects()->GetZobObject("ArchivedObject"), nullptr);
}

TEST_F(RegressionP0, LoadPackWithMeshAndTexture)
{
	std::string packPath = std::filesystem::absolute("DirectZobEngine_unittests/fixtures/p0/assets-pack").generic_string() + "/";
	std::string packFile = "scene-with-assets.dzp";
	SceneLoader::LoadPack(packPath, packFile);
	SceneLoader::Update();
	ASSERT_TRUE(SceneLoader::LoadFromArchive());
	auto* parent = Objects()->GetZobObject("Parent");
	ASSERT_NE(parent, nullptr);
	auto* component = parent->GetComponent<ZobComponentMesh>();
	ASSERT_NE(component, nullptr);
	auto* mesh = component->GetMesh();
	ASSERT_NE(mesh, nullptr);
	ASSERT_EQ(mesh->GetNbTriangles(), 1u);
	auto* material = mesh->GetTriangles()->at(0).material;
	ASSERT_NE(material, nullptr);
	ASSERT_NE(material->GetDiffuseTexture(), nullptr);
	EXPECT_GT(material->GetDiffuseTexture()->GetWidth(), 0u);
	EXPECT_GT(material->GetDiffuseTexture()->GetHeight(), 0u);
	for (const char* path : { "./", "/", "folder/../", "\\" })
	{
		ZobFilePath asset("triangle", path, "triangle.obj", false);
		ASSERT_TRUE(asset.IsValid()) << path;
		asset.LoadData();
		ASSERT_NE(asset.GetData(), nullptr);
		EXPECT_GT(asset.GetDataLength(), 0);
		EXPECT_NE(std::string(asset.GetData()).find("mtllib triangle.mtl"), std::string::npos);
	}
	ZobFilePath outside("outside", "../", "triangle.obj", false);
	EXPECT_FALSE(outside.IsValid());
}

TEST_F(RegressionP0, InvalidPacksReportErrorsAndPreserveScene)
{
	Load("scene.dzs");
	const std::filesystem::path fixtures = std::filesystem::absolute("DirectZobEngine_unittests/fixtures/p0");
	std::string invalidPath = Path();
	std::string invalidFile = "not-a-zip.dzp";
	{
		std::ofstream file(directory / invalidFile);
		ASSERT_TRUE(file.is_open());
		file << "not a zip";
	}
	std::vector<std::pair<std::string, std::string>> invalidPacks = {
		{ invalidPath, "missing.dzp" },
		{ invalidPath, invalidFile },
		{ fixtures.generic_string() + "/", "missing-entry.dzp" },
		{ (fixtures / "invalid-pack").generic_string() + "/", "missing-scene.dzp" },
		{ (fixtures / "malformed-pack").generic_string() + "/", "malformed-scene.dzp" }
	};
	for (auto& pack : invalidPacks)
	{
		testing::internal::CaptureStdout();
		SceneLoader::LoadPack(pack.first, pack.second);
		SceneLoader::Update();
		std::string output = testing::internal::GetCapturedStdout();
		EXPECT_NE(output.find("archive"), std::string::npos) << pack.second << ": " << output;
		EXPECT_NE(Objects()->GetZobObject("Parent/Child"), nullptr) << pack.second;
		EXPECT_FALSE(SceneLoader::LoadFromArchive()) << pack.second;
	}
	std::string packPath = fixtures.generic_string() + "/";
	std::string packFile = "archive.dzp";
	SceneLoader::LoadPack(packPath, packFile);
	SceneLoader::Update();
	EXPECT_NE(Objects()->GetZobObject("ArchivedObject"), nullptr);
}

TEST_F(RegressionP0, InvalidPackKeepsCurrentArchiveMounted)
{
	std::string packPath = std::filesystem::absolute("DirectZobEngine_unittests/fixtures/p0").generic_string() + "/";
	std::string packFile = "archive.dzp";
	SceneLoader::LoadPack(packPath, packFile);
	SceneLoader::Update();
	ASSERT_NE(Objects()->GetZobObject("ArchivedObject"), nullptr);
	std::string badPath = packPath + "malformed-pack/";
	std::string badFile = "malformed-scene.dzp";
	testing::internal::CaptureStdout();
	SceneLoader::LoadPack(badPath, badFile);
	SceneLoader::Update();
	std::string output = testing::internal::GetCapturedStdout();
	EXPECT_NE(output.find("Error"), std::string::npos);
	EXPECT_TRUE(SceneLoader::LoadFromArchive());
	EXPECT_NE(Objects()->GetZobObject("ArchivedObject"), nullptr);
	ASSERT_NE(PHYSFS_getRealDir("0"), nullptr);
	EXPECT_EQ(std::string(PHYSFS_getRealDir("0")), packPath + packFile);
}

TEST_F(RegressionP0, SwitchingPacksClosesEntryFiles)
{
	std::string originalPath = std::filesystem::absolute("DirectZobEngine_unittests/fixtures/p0").generic_string() + "/";
	std::string packFile = "archive.dzp";
	SceneLoader::LoadPack(originalPath, packFile);
	SceneLoader::Update();
	ASSERT_NE(Objects()->GetZobObject("ArchivedObject"), nullptr);
	ASSERT_TRUE(std::filesystem::copy_file(std::filesystem::path(originalPath) / packFile, directory / packFile));
	std::string temporaryPath = Path();
	SceneLoader::LoadPack(temporaryPath, packFile);
	SceneLoader::Update();
	ASSERT_NE(Objects()->GetZobObject("ArchivedObject"), nullptr);
	ASSERT_NE(PHYSFS_getRealDir("0"), nullptr);
	EXPECT_EQ(std::string(PHYSFS_getRealDir("0")), temporaryPath + packFile);
	SceneLoader::LoadPack(originalPath, packFile);
	SceneLoader::Update();
	ASSERT_NE(PHYSFS_getRealDir("0"), nullptr);
	EXPECT_EQ(std::string(PHYSFS_getRealDir("0")), originalPath + packFile);
}

TEST_F(RegressionP0, MissingSceneInPackDoesNotExitAndCanRecover)
{
	std::string packPath = std::filesystem::absolute("DirectZobEngine_unittests/fixtures/p0").generic_string() + "/";
	std::string packFile = "archive.dzp";
	SceneLoader::LoadPack(packPath, packFile);
	SceneLoader::Update();
	ASSERT_NE(Objects()->GetZobObject("ArchivedObject"), nullptr);
	std::string path;
	std::string file = "missing.dzs";
	testing::internal::CaptureStdout();
	SceneLoader::LoadScene(path, file, nullptr, true);
	SceneLoader::Update();
	std::string output = testing::internal::GetCapturedStdout();
	EXPECT_NE(output.find("missing.dzs"), std::string::npos);
	EXPECT_NE(Objects()->GetZobObject("ArchivedObject"), nullptr);
	EXPECT_TRUE(SceneLoader::LoadFromArchive());
	Load("scene.dzs");
	EXPECT_NE(Objects()->GetZobObject("Parent/Child"), nullptr);
}

TEST_F(RegressionP0, MissingAndMalformedScenesReportErrorAndCanRecover)
{
	{
		std::ofstream malformed(directory / "malformed.dzs");
		ASSERT_TRUE(malformed.is_open());
		malformed << "<Scene><ZobObject";
		ASSERT_TRUE(malformed.good());
	}
	for (const char* name : { "missing.dzs", "malformed.dzs" })
	{
		testing::internal::CaptureStdout();
		Load(name);
		std::string output = testing::internal::GetCapturedStdout();
		EXPECT_NE(output.find("Error loading"), std::string::npos) << name << ": " << output;
		Load("scene.dzs");
		EXPECT_NE(Objects()->GetZobObject("Parent/Child"), nullptr) << name;
	}
}

TEST_F(RegressionP0, InvalidSceneDoesNotNotifySuccessOrReplaceCurrentScene)
{
	Load("scene.dzs");
	auto* original = Objects()->GetZobObject("Parent");
	ASSERT_NE(original, nullptr);
	{
		std::ofstream malformed(directory / "malformed.dzs");
		ASSERT_TRUE(malformed.is_open());
		malformed << "<Scene><ZobObject";
	}
	{
		std::ofstream wrongRoot(directory / "wrong-root.dzs");
		ASSERT_TRUE(wrongRoot.is_open());
		wrongRoot << "<NotAScene />";
	}
	p0SceneLoadedCallbacks = 0;
	auto* engine = DirectZob::GetInstance();
	for (const char* name : { "missing.dzs", "malformed.dzs", "wrong-root.dzs" })
	{
		std::string path = Path();
		std::string file = name;
		testing::internal::CaptureStdout();
		engine->LoadScene(path, file, CountP0SceneLoaded, nullptr);
		SceneLoader::Update();
		std::string output = testing::internal::GetCapturedStdout();
		EXPECT_NE(output.find("Error"), std::string::npos) << name << ": " << output;
		EXPECT_EQ(p0SceneLoadedCallbacks, 0) << name;
		EXPECT_EQ(Objects()->GetZobObject("Parent"), original) << name;
	}
	std::string path = Path();
	std::string file = "scene.dzs";
	engine->LoadScene(path, file, CountP0SceneLoaded, nullptr);
	SceneLoader::Update();
	EXPECT_EQ(p0SceneLoadedCallbacks, 1);
	engine->LoadScene(path, file, nullptr, nullptr);
	SceneLoader::Update();
}

TEST_F(RegressionP0, ReparentRejectsCyclesAndDeletesSubtree)
{
	std::string parentName = "parent";
	std::string childName = "child";
	std::string otherName = "other";
	auto* parent = Objects()->CreateZobObject(nullptr, parentName);
	auto* child = Objects()->CreateZobObject(parent, childName);
	auto* other = Objects()->CreateZobObject(nullptr, otherName);
	parent->SetLocalPosition(2, 0, 0);
	child->SetLocalPosition(1, 0, 0);
	ZobVector3 before = child->GetWorldPosition();
	child->SetParent(other);
	EXPECT_EQ(child->GetParent(), other);
	EXPECT_EQ(child->GetWorldPosition(), before);
	child->SetParent(parent);
	parent->SetParent(child);
	EXPECT_NE(parent->GetParent(), child);
	parent->SetParent(parent);
	EXPECT_NE(parent->GetParent(), parent);
	Objects()->RemoveZobObject(parent);
	Objects()->DeleteMarkedObjects();
	EXPECT_EQ(Objects()->GetZobObject("parent"), nullptr);
	EXPECT_NE(Objects()->GetZobObject("other"), nullptr);
}

TEST_F(RegressionP0, SaveAndLoadAssetUnderDifferentParents)
{
	Load("scene.dzs");
	auto* original = Objects()->GetZobObject("Parent");
	ASSERT_NE(original, nullptr);
	std::string asset = Path() + "object.dza";
	original->SaveAsAsset(asset);
	ASSERT_TRUE(std::filesystem::is_regular_file(asset));
	auto* imported = SceneLoader::LoadAsset(nullptr, Path(), "object.dza");
	ASSERT_NE(imported, nullptr);
	EXPECT_NE(imported->GetIdValue(), original->GetIdValue());
	ASSERT_NE(imported->GetChild("Child"), nullptr);
	EXPECT_NE(imported->GetChild("Child")->GetIdValue(), original->GetChild("Child")->GetIdValue());
	auto* importedMesh = imported->GetComponent<ZobComponentMesh>();
	ASSERT_NE(importedMesh, nullptr);
	ASSERT_NE(importedMesh->GetMesh(), nullptr);
	EXPECT_EQ(importedMesh->GetMesh()->GetNbTriangles(), 1u);
	EXPECT_EQ(imported->GetLocalPosition(), original->GetLocalPosition());
	auto* other = Objects()->CreateZobObject(nullptr, asset);
	auto* nested = SceneLoader::LoadAsset(other, Path(), "object.dza");
	ASSERT_NE(nested, nullptr);
	EXPECT_EQ(nested->GetParent(), other);
	EXPECT_NE(nested->GetChild("Child"), nullptr);
	EXPECT_NE(nested->GetIdValue(), imported->GetIdValue());
}

TEST_F(RegressionP0, DuplicateCopiesHierarchyAndDoesNotWriteAFile)
{
	Load("scene.dzs");
	auto* original = Objects()->GetZobObject("Parent");
	ASSERT_NE(original, nullptr);
	struct RestoreWorkingDirectory
	{
		std::filesystem::path path;
		~RestoreWorkingDirectory() { std::filesystem::current_path(path); }
	} restore{ std::filesystem::current_path() };
	std::filesystem::current_path(directory);
	const auto filesBefore = std::distance(std::filesystem::directory_iterator(directory), std::filesystem::directory_iterator());
	auto* duplicate = original->Duplicate();
	ASSERT_NE(duplicate, nullptr);
	EXPECT_EQ(duplicate->GetName(), "Parent_duplicate");
	EXPECT_EQ(duplicate->GetParent(), original->GetParent());
	EXPECT_NE(duplicate->GetIdValue(), original->GetIdValue());
	EXPECT_EQ(duplicate->GetLocalPosition(), original->GetLocalPosition());
	auto* child = duplicate->GetChild("Child");
	ASSERT_NE(child, nullptr);
	ASSERT_NE(original->GetChild("Child"), nullptr);
	EXPECT_NE(child->GetIdValue(), original->GetChild("Child")->GetIdValue());
	auto* mesh = duplicate->GetComponent<ZobComponentMesh>();
	ASSERT_NE(mesh, nullptr);
	ASSERT_NE(mesh->GetMesh(), nullptr);
	EXPECT_EQ(mesh->GetMesh()->GetNbTriangles(), 1u);
	const auto filesAfter = std::distance(std::filesystem::directory_iterator(directory), std::filesystem::directory_iterator());
	EXPECT_EQ(filesAfter, filesBefore);
}

TEST_F(RegressionP0, FilePathRoundTripAndMissingFile)
{
	SceneLoader::SetWorkSpace(Path());
	ZobFilePath source("triangle", "sub folder\\", "file.obj", false);
	std::string serialized = source.Serialize();
	ZobFilePath restored;
	restored.Unserialize(serialized);
	EXPECT_EQ(restored.GetName(), "triangle");
	EXPECT_EQ(restored.GetPath(), "sub folder/");
	EXPECT_EQ(restored.GetFile(), "file.obj");
	EXPECT_FALSE(restored.IsAbsolute());
	EXPECT_EQ(restored.GetFullPath(), Path() + "sub folder/file.obj");
	EXPECT_FALSE(restored.IsValid());
	ZobFilePath existing("mesh", Path(), "triangle.obj", true);
	EXPECT_TRUE(existing.IsValid());
}

TEST_F(RegressionP0, MissingMeshIsReportedAndNotRegistered)
{
	auto* meshes = DirectZob::GetInstance()->GetMeshManager();
	const int initialCount = meshes->GetNbMeshes();
	ZobFilePath missing("missing", Path(), "missing.obj", true);
	testing::internal::CaptureStdout();
	auto* mesh = meshes->LoadMesh(&missing, nullptr);
	std::string output = testing::internal::GetCapturedStdout();
	EXPECT_EQ(mesh, nullptr);
	EXPECT_EQ(meshes->GetNbMeshes(), initialCount);
	EXPECT_NE(output.find("missing.obj"), std::string::npos);
}

TEST_F(RegressionP0, MissingGraphicMeshCanBeReplaced)
{
	std::string name = "object";
	auto* object = Objects()->CreateZobObject(nullptr, name);
	ZobFilePath missing("missing", Path(), "missing.obj", true);
	testing::internal::CaptureStdout();
	auto* component = object->LoadMesh(missing, false);
	std::string output = testing::internal::GetCapturedStdout();
	ASSERT_NE(component, nullptr);
	EXPECT_EQ(component->GetMesh(), nullptr);
	EXPECT_NE(output.find("missing.obj"), std::string::npos);
	component->SetVisible(false);
	ZobFilePath valid("triangle", Path(), "triangle.obj", true);
	component->Set(valid);
	ASSERT_NE(component->GetMesh(), nullptr);
	EXPECT_EQ(component->GetMesh()->GetNbTriangles(), 1u);
}

TEST_F(RegressionP0, MissingPhysicsMeshDoesNotCreateCollider)
{
	std::string name = "physics";
	auto* object = Objects()->CreateZobObject(nullptr, name);
	TiXmlElement componentNode("Component");
	componentNode.SetAttribute("Type", "PhysicMesh");
	TiXmlElement pathNode("Var");
	pathNode.SetAttribute("Name", "Mesh");
	const std::string value = "missing;" + Path() + ";missing.obj;1";
	pathNode.SetAttribute("value", value.c_str());
	componentNode.InsertEndChild(pathNode);
	auto* component = ZobComponentFactory::CreateComponent(object, &componentNode);
	ASSERT_NE(component, nullptr);
	testing::internal::CaptureStdout();
	component->Init(nullptr);
	std::string output = testing::internal::GetCapturedStdout();
	EXPECT_NE(output.find("missing.obj"), std::string::npos);
	EXPECT_EQ(object->GetPhysicComponentNoConst()->GetRigidBody()->getNbColliders(), 0u);
}

TEST_F(RegressionP0, RelativePathsResolveAfterWorkspaceMove)
{
	const auto moved = directory / "moved workspace";
	ASSERT_TRUE(std::filesystem::create_directory(moved));
	ASSERT_TRUE(std::filesystem::copy_file(directory / "triangle.obj", moved / "triangle.obj"));
	SceneLoader::SetWorkSpace(moved.generic_string() + "/");
	ZobFilePath restored;
	restored.Unserialize("triangle;./;triangle.obj;0");
	EXPECT_TRUE(restored.IsValid());
	EXPECT_EQ(restored.GetFullPath(), moved.generic_string() + "/./triangle.obj");
}

TEST_F(RegressionP0, CameraCanBeSwitchedAndRemoved)
{
	Load("scene.dzs");
	auto* cameras = DirectZob::GetInstance()->GetCameraManager();
	auto* first = cameras->GetCurrentCamera();
	ASSERT_NE(first, nullptr);
	std::string name = "second";
	auto* second = cameras->CreateCamera(name, Camera::eCamera_base, 45.0f, nullptr);
	ASSERT_NE(second, nullptr);
	EXPECT_EQ(second->GetName(), name);
	EXPECT_EQ(cameras->GetCamera(name), second);
	EXPECT_EQ(cameras->CreateCamera(name, Camera::eCamera_base, 45.0f, nullptr), nullptr);
	cameras->SetNextCamera(name);
	cameras->UpdateAfter();
	EXPECT_EQ(cameras->GetCurrentCamera(), second);
	delete second;
	EXPECT_EQ(cameras->GetCurrentCamera(), nullptr);
	EXPECT_EQ(cameras->GetCameras()->size(), 1u);
	EXPECT_EQ(cameras->GetCameras()->at(0), first);
}

TEST_F(RegressionP0, SavedTransformsCanBeRestoredAfterSimulationChanges)
{
	std::string name = "object";
	auto* object = Objects()->CreateZobObject(nullptr, name);
	object->SetLocalPosition(1, 2, 3);
	Objects()->SaveTransforms();
	DirectZob::GetInstance()->StartPhysic();
	EXPECT_TRUE(DirectZob::GetInstance()->IsPhysicPlaying());
	object->SetLocalPosition(4, 5, 6);
	DirectZob::GetInstance()->StopPhysic(false);
	EXPECT_FALSE(DirectZob::GetInstance()->IsPhysicPlaying());
	DirectZob::GetInstance()->StartPhysic();
	EXPECT_TRUE(DirectZob::GetInstance()->IsPhysicPlaying());
	DirectZob::GetInstance()->StopPhysic(true);
	Objects()->RestoreTransforms();
	EXPECT_EQ(object->GetLocalPosition(), ZobVector3(1, 2, 3));
}

TEST_F(RegressionP0, PhysicsMovesDynamicBodyButNotStaticBody)
{
	std::string dynamicName = "dynamic";
	std::string staticName = "static";
	auto* dynamicObject = Objects()->CreateZobObject(nullptr, dynamicName);
	auto* staticObject = Objects()->CreateZobObject(nullptr, staticName);
	auto* dynamicBody = dynamicObject->GetPhysicComponentNoConst()->GetRigidBody();
	auto* staticBody = staticObject->GetPhysicComponentNoConst()->GetRigidBody();
	dynamicBody->setType(reactphysics3d::BodyType::DYNAMIC);
	staticBody->setType(reactphysics3d::BodyType::STATIC);
	const float dynamicStart = dynamicBody->getTransform().getPosition().y;
	const float staticStart = staticBody->getTransform().getPosition().y;
	auto* physics = DirectZob::GetInstance()->GetPhysicsEngine();
	physics->ResetAccumulator();
	for (int i = 0; i < 60; ++i)
	{
		physics->StartUpdatePhysic(1.0f / 60.0f);
		physics->WaitForUpdatePhysicEnd();
	}
	EXPECT_LT(dynamicBody->getTransform().getPosition().y, dynamicStart);
	EXPECT_FLOAT_EQ(staticBody->getTransform().getPosition().y, staticStart);
}
