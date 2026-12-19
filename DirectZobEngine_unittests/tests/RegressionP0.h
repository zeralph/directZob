#pragma once

#include <chrono>
#include <cmath>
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
#include "../../DirectZobEngine/Components/ZobComponentCar.h"
#include "../../DirectZobEngine/Components/GraphicComponents/ZobComponentSprite.h"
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
		for (const char* name : { "scene.dzs", "triangle.obj", "triangle.mtl", "scene-b.dzs", "other.obj", "other.mtl" })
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

TEST_F(RegressionP0, RecreateSceneObjectWithOriginalId)
{
	std::string parentName = "parent";
	std::string name = "created";
	auto* parent = Objects()->CreateZobObject(nullptr, parentName);
	auto* original = Objects()->CreateZobObject(parent, name);
	ASSERT_NE(original, nullptr);
	const zobId id = original->GetIdValue();
	EXPECT_EQ(Objects()->CreateZobObjectWithId(parent, name, id), nullptr);
	EXPECT_EQ(ZobEntity::GetEntity<ZobObject>(id), original);

	Objects()->RemoveZobObject(original);
	Objects()->DeleteMarkedObjects();
	ASSERT_EQ(ZobEntity::GetEntity<ZobObject>(id), nullptr);
	EXPECT_EQ(Objects()->CreateZobObjectWithId(parent, name, 0), nullptr);
	EXPECT_EQ(Objects()->CreateZobObjectWithId(parent, "root", id), nullptr);

	auto* restored = Objects()->CreateZobObjectWithId(parent, name, id);
	ASSERT_NE(restored, nullptr);
	EXPECT_EQ(ZobEntity::GetEntity<ZobObject>(id), restored);
	EXPECT_EQ(restored->GetName(), name);
	EXPECT_EQ(restored->GetParent(), parent);
	EXPECT_EQ(restored->GetLocalPosition(), ZobVector3(0, 0, 0));
	EXPECT_EQ(restored->GetLocalScale(), ZobVector3(1, 1, 1));
	for (const auto& variable : *restored->GetVariablesExposer()->GetWrappedVariables())
	{
		if (variable.ptr)
			EXPECT_EQ(variable.id, id) << variable.name;
	}
}

TEST_F(RegressionP0, LoadSceneWithHierarchyMeshCameraAndLight)
{
	TiXmlDocument scene((directory / "scene.dzs").string().c_str());
	ASSERT_TRUE(scene.LoadFile());
	auto* root = scene.FirstChildElement("Scene");
	ASSERT_NE(root, nullptr);
	auto* object = root->FirstChildElement("ZobObject");
	ASSERT_NE(object, nullptr);
	auto* components = object->FirstChildElement("Components");
	ASSERT_NE(components, nullptr);
	TiXmlElement car("Component");
	car.SetAttribute("Type", "Car");
	car.SetAttribute("Guid", "2007000005");
	TiXmlElement wheel("Var");
	wheel.SetAttribute("Name", "Front left wheel");
	wheel.SetAttribute("value", "4002000002");
	car.InsertEndChild(wheel);
	components->InsertEndChild(car);
	ASSERT_TRUE(scene.SaveFile((directory / "scene-with-reference.dzs").string().c_str()));
	Load("scene-with-reference.dzs");
	auto* parent = Objects()->GetZobObject("Parent");
	ASSERT_NE(parent, nullptr);
	EXPECT_EQ(parent->GetIdValue(), 4002000001ULL);
	EXPECT_EQ(parent->GetLocalPosition(), ZobVector3(1, 2, 3));
	auto* child = Objects()->GetZobObject("Parent/Child");
	ASSERT_NE(child, nullptr);
	EXPECT_EQ(child->GetParent(), parent);
	EXPECT_EQ(child->GetWorldPosition(), ZobVector3(3, 2, 3));
	auto* carComponent = parent->GetComponent<ZobComponentCar>();
	ASSERT_NE(carComponent, nullptr);
	bool foundReference = false;
	for (const auto& wrapper : *carComponent->GetVariablesExposer()->GetWrappedVariables())
	{
		if (wrapper.name == "Front left wheel" && wrapper.type == ZobVariablesExposer::eWrapperType_zobEntity)
		{
			foundReference = true;
			EXPECT_EQ(wrapper.getEntity(wrapper.ptr), child);
		}
	}
	EXPECT_TRUE(foundReference);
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
	parent->SetLocalScale(1.5f, 2.0f, 2.5f);
	parent->SetLocalRotation(10, 20, 30, false);
	const ZobVector3 expectedRotation = parent->GetLocalRotation();
	auto* originalMesh = parent->GetComponent<ZobComponentMesh>();
	ASSERT_NE(originalMesh, nullptr);
	originalMesh->GetRenderOptions()->bTransparency = true;
	auto* originalChild = parent->GetChild("Child");
	ASSERT_NE(originalChild, nullptr);
	auto* originalCar = ZobComponentFactory::CreateComponent(parent, "Car", false);
	ASSERT_NE(originalCar, nullptr);
	TiXmlElement references("Component");
	TiXmlElement wheel("Var");
	wheel.SetAttribute("Name", "Front left wheel");
	wheel.SetAttribute("value", originalChild->ZobIdToString().c_str());
	references.InsertEndChild(wheel);
	originalCar->GetVariablesExposer()->ReadNode(&references);
	const zobId carId = originalCar->GetIdValue();
	std::string path = Path();
	std::string file = "saved.dzs";
	SceneLoader::SaveScene(path, file);
	ASSERT_TRUE(std::filesystem::is_regular_file(directory / file));
	Load(file);
	parent = Objects()->GetZobObject("Parent");
	ASSERT_NE(parent, nullptr);
	EXPECT_EQ(parent->GetIdValue(), 4002000001ULL);
	EXPECT_EQ(parent->GetLocalPosition(), ZobVector3(4, 5, 6));
	EXPECT_EQ(parent->GetLocalScale(), ZobVector3(1.5f, 2.0f, 2.5f));
	const ZobVector3 reloadedRotation = parent->GetLocalRotation();
	// Scene files store quaternion components to five decimal places.
	EXPECT_NEAR(reloadedRotation.x, expectedRotation.x, 0.005f);
	EXPECT_NEAR(reloadedRotation.y, expectedRotation.y, 0.005f);
	EXPECT_NEAR(reloadedRotation.z, expectedRotation.z, 0.005f);
	auto* child = Objects()->GetZobObject("Parent/Child");
	ASSERT_NE(child, nullptr);
	EXPECT_EQ(child->GetIdValue(), 4002000002ULL);
	EXPECT_EQ(child->GetParent(), parent);
	EXPECT_EQ(child->GetLocalPosition(), ZobVector3(2, 0, 0));
	auto* mesh = parent->GetComponent<ZobComponentMesh>();
	ASSERT_NE(mesh, nullptr);
	EXPECT_EQ(mesh->GetIdValue(), 2007000001ULL);
	EXPECT_TRUE(mesh->IsEnabled());
	EXPECT_TRUE(mesh->GetRenderOptions()->bTransparency);
	ASSERT_NE(mesh->GetMesh(), nullptr);
	EXPECT_EQ(mesh->GetMesh()->GetNbTriangles(), 1u);
	ASSERT_NE(mesh->GetMesh()->GetTriangles()->at(0).material, nullptr);
	ASSERT_NE(mesh->GetMesh()->GetTriangles()->at(0).material->GetDiffuseTexture(), nullptr);
	auto* reloadedCar = parent->GetComponent<ZobComponentCar>();
	ASSERT_NE(reloadedCar, nullptr);
	EXPECT_EQ(reloadedCar->GetIdValue(), carId);
	bool foundReference = false;
	for (const auto& wrapper : *reloadedCar->GetVariablesExposer()->GetWrappedVariables())
	{
		if (wrapper.name == "Front left wheel" && wrapper.type == ZobVariablesExposer::eWrapperType_zobEntity)
		{
			foundReference = true;
			EXPECT_EQ(wrapper.getEntity(wrapper.ptr), child);
		}
	}
	EXPECT_TRUE(foundReference);
	TiXmlElement savedComponents("Components");
	mesh->SaveUnderNode(&savedComponents);
	auto* componentNode = savedComponents.FirstChildElement("Component");
	ASSERT_NE(componentNode, nullptr);
	TiXmlElement* fileVariable = nullptr;
	for (auto* variable = componentNode->FirstChildElement("Var"); variable; variable = variable->NextSiblingElement("Var"))
	{
		const char* name = variable->Attribute("Name");
		if (name && std::string(name) == "File")
		{
			fileVariable = variable;
			break;
		}
	}
	ASSERT_NE(fileVariable, nullptr);
	ASSERT_NE(fileVariable->Attribute("value"), nullptr);
	EXPECT_STREQ(fileVariable->Attribute("value"), "triangle;./;triangle.obj;0");
	auto* capsule = Objects()->GetZobObject("Parent/Capsule");
	ASSERT_NE(capsule, nullptr);
	EXPECT_EQ(capsule->GetIdValue(), 4002000003ULL);
	EXPECT_EQ(capsule->GetParent(), parent);
	for (auto* object : { parent, child, capsule })
	{
		ASSERT_NE(object->GetPhysicComponentNoConst(), nullptr);
		ASSERT_NE(object->GetPhysicComponentNoConst()->GetRigidBody(), nullptr);
		EXPECT_EQ(object->GetPhysicComponentNoConst()->GetRigidBody()->getNbColliders(), 1u);
	}
	ASSERT_NE(DirectZob::GetInstance()->GetCameraManager()->GetCurrentCamera(), nullptr);
	EXPECT_EQ(DirectZob::GetInstance()->GetCameraManager()->GetCurrentCamera()->GetName(), "SceneCamera");
	EXPECT_FLOAT_EQ(DirectZob::GetInstance()->GetCameraManager()->GetCurrentCamera()->GetFov(), 60.0f);
	ASSERT_NE(DirectZob::GetInstance()->GetLightManager()->GetLight("SceneLight"), nullptr);
	EXPECT_FLOAT_EQ(DirectZob::GetInstance()->GetLightManager()->GetLight("SceneLight")->GetIntensity(), 2.0f);
}

TEST_F(RegressionP0, FailedSaveAsKeepsPreviousFastSaveTarget)
{
	Load("scene.dzs");
	auto* parent = Objects()->GetZobObject("Parent");
	ASSERT_NE(parent, nullptr);
	parent->SetLocalPosition(4, 5, 6);
	const std::string destination = directory.string();
	ASSERT_TRUE(SceneLoader::SaveScene(destination, "saved.dzs"));
	ASSERT_TRUE(std::filesystem::is_regular_file(directory / "saved.dzs"));
	EXPECT_FALSE(SceneLoader::SaveScene((directory / "missing").string(), "failed.dzs"));
	EXPECT_EQ(SceneLoader::GetResourcePath(), Path());
	parent->SetLocalPosition(7, 8, 9);
	ASSERT_TRUE(SceneLoader::SaveScene());
	Load("saved.dzs");
	parent = Objects()->GetZobObject("Parent");
	ASSERT_NE(parent, nullptr);
	EXPECT_EQ(parent->GetLocalPosition(), ZobVector3(7, 8, 9));
}

TEST_F(RegressionP0, SaveImmediatelyAfterWorldAxisAndMatrixTransforms)
{
	Load("scene.dzs");
	auto* parent = Objects()->GetZobObject("Parent");
	ASSERT_NE(parent, nullptr);
	parent->SetLocalScale(2, 3, 4);
	std::string worldName = "world-transform";
	auto* worldObject = Objects()->CreateZobObject(parent, worldName);
	worldObject->SetWorldScale(4, 6, 8);
	worldObject->SetWorldRotation(15, 25, 35);
	const auto worldRotation = worldObject->GetPhysicComponent()->GetLocalTransform().getOrientation();
	std::string axisName = "axis-transform";
	auto* axisObject = Objects()->CreateZobObject(nullptr, axisName);
	ZobVector3 axis(0, 1, 0);
	axisObject->SetLocalOrientation(&axis, 0.5f, false);
	const auto axisRotation = axisObject->GetPhysicComponent()->GetLocalTransform().getOrientation();
	std::string matrixName = "matrix-transform";
	auto* matrixObject = Objects()->CreateZobObject(nullptr, matrixName);
	double matrix[16] = { 0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1, 0, 3, 4, 5, 1 };
	matrixObject->SetLocalFromOpenglMatrix(matrix);
	const auto matrixRotation = matrixObject->GetPhysicComponent()->GetLocalTransform().getOrientation();

	std::string path = Path();
	std::string file = "transforms.dzs";
	SceneLoader::SaveScene(path, file);
	ASSERT_TRUE(std::filesystem::is_regular_file(directory / file));
	Load(file);
	worldObject = Objects()->GetZobObject("Parent/world-transform");
	axisObject = Objects()->GetZobObject(axisName);
	matrixObject = Objects()->GetZobObject(matrixName);
	ASSERT_NE(worldObject, nullptr);
	ASSERT_NE(axisObject, nullptr);
	ASSERT_NE(matrixObject, nullptr);
	EXPECT_EQ(worldObject->GetLocalScale(), ZobVector3(2, 2, 2));
	EXPECT_EQ(matrixObject->GetLocalPosition(), ZobVector3(3, 4, 5));
	for (const auto& entry : { std::make_pair(worldObject, worldRotation),
		std::make_pair(axisObject, axisRotation), std::make_pair(matrixObject, matrixRotation) })
	{
		const auto rotation = entry.first->GetPhysicComponent()->GetLocalTransform().getOrientation();
		const float dot = rotation.x * entry.second.x + rotation.y * entry.second.y +
			rotation.z * entry.second.z + rotation.w * entry.second.w;
		EXPECT_NEAR(std::abs(dot), 1.0f, 0.00001f);
	}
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
	Load("scene.dzs");
	auto* original = Objects()->GetZobObject("Parent");
	ASSERT_NE(original, nullptr);
	const zobId originalId = original->GetIdValue();
	const int meshes = DirectZob::GetInstance()->GetMeshManager()->GetNbMeshes();
	const int materials = DirectZob::GetInstance()->GetMaterialManager()->GetNbMaterials();
	const auto bodies = DirectZob::GetInstance()->GetPhysicsEngine()->GetWorld()->getNbRigidBodies();
	EXPECT_GT(meshes, 0);
	EXPECT_GT(materials, 0);
	EXPECT_GT(bodies, 1u);
	Load("scene-b.dzs");
	EXPECT_EQ(Objects()->GetZobObject("Parent"), nullptr);
	EXPECT_EQ(ZobEntity::GetEntity<ZobObject>(originalId), nullptr);
	EXPECT_EQ(DirectZob::GetInstance()->GetCameraManager()->GetCurrentCamera(), nullptr);
	EXPECT_TRUE(DirectZob::GetInstance()->GetLightManager()->GetLights()->empty());
	auto* other = Objects()->GetZobObject("Other");
	ASSERT_NE(other, nullptr);
	EXPECT_EQ(other->GetIdValue(), 4002000101ULL);
	EXPECT_EQ(other->GetLocalPosition(), ZobVector3(7, 8, 9));
	auto* otherChild = other->GetChild("OtherChild");
	ASSERT_NE(otherChild, nullptr);
	auto* otherCar = other->GetComponent<ZobComponentCar>();
	ASSERT_NE(otherCar, nullptr);
	bool foundReference = false;
	for (const auto& wrapper : *otherCar->GetVariablesExposer()->GetWrappedVariables())
	{
		if (wrapper.name == "Front left wheel" && wrapper.type == ZobVariablesExposer::eWrapperType_zobEntity)
		{
			foundReference = true;
			EXPECT_EQ(wrapper.getEntity(wrapper.ptr), otherChild);
		}
	}
	EXPECT_TRUE(foundReference);
	auto* otherMesh = other->GetComponent<ZobComponentMesh>();
	ASSERT_NE(otherMesh, nullptr);
	ASSERT_NE(otherMesh->GetMesh(), nullptr);
	ASSERT_EQ(otherMesh->GetMesh()->GetNbTriangles(), 1u);
	const auto* otherMaterial = otherMesh->GetMesh()->GetTriangles()->at(0).material;
	ASSERT_NE(otherMaterial, nullptr);
	EXPECT_EQ(otherMaterial->GetName(), "other.other_surface");
	EXPECT_EQ(DirectZob::GetInstance()->GetMaterialManager()->GetMaterial("triangle.surface"), nullptr);
	Load("scene.dzs");
	EXPECT_EQ(Objects()->GetZobObject("Other"), nullptr);
	EXPECT_EQ(ZobEntity::GetEntity<ZobObject>(4002000101ULL), nullptr);
	EXPECT_EQ(ZobEntity::GetEntity<ZobObject>(4002000102ULL), nullptr);
	EXPECT_EQ(ZobEntity::GetEntity<ZobComponent>(2007000102ULL), nullptr);
	EXPECT_EQ(DirectZob::GetInstance()->GetMaterialManager()->GetMaterial("other.other_surface"), nullptr);
	auto* reloaded = Objects()->GetZobObject("Parent");
	ASSERT_NE(reloaded, nullptr);
	EXPECT_EQ(reloaded->GetIdValue(), originalId);
	EXPECT_EQ(reloaded->GetLocalPosition(), ZobVector3(1, 2, 3));
	EXPECT_NE(Objects()->GetZobObject("Parent/Child"), nullptr);
	EXPECT_EQ(DirectZob::GetInstance()->GetMeshManager()->GetNbMeshes(), meshes);
	EXPECT_EQ(DirectZob::GetInstance()->GetMaterialManager()->GetNbMaterials(), materials);
	EXPECT_EQ(DirectZob::GetInstance()->GetPhysicsEngine()->GetWorld()->getNbRigidBodies(), bodies);
	EXPECT_NE(DirectZob::GetInstance()->GetCameraManager()->GetCurrentCamera(), nullptr);
	EXPECT_NE(DirectZob::GetInstance()->GetLightManager()->GetLight("SceneLight"), nullptr);

	SceneLoader::NewScene(Path());
	EXPECT_EQ(Objects()->GetZobObject("Parent"), nullptr);
	EXPECT_EQ(ZobEntity::GetEntity<ZobObject>(originalId), nullptr);
	EXPECT_EQ(DirectZob::GetInstance()->GetMeshManager()->GetNbMeshes(), 0);
	EXPECT_EQ(DirectZob::GetInstance()->GetMaterialManager()->GetNbMaterials(), 0);
	EXPECT_TRUE(DirectZob::GetInstance()->GetCameraManager()->GetCameras()->empty());
	EXPECT_TRUE(DirectZob::GetInstance()->GetLightManager()->GetLights()->empty());
	EXPECT_EQ(DirectZob::GetInstance()->GetPhysicsEngine()->GetWorld()->getNbRigidBodies(), 1u);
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

TEST_F(RegressionP0, MissingSceneMeshReportsErrorAndCanRecover)
{
	ASSERT_TRUE(std::filesystem::remove(directory / "triangle.obj"));
	testing::internal::CaptureStdout();
	Load("scene.dzs");
	const std::string output = testing::internal::GetCapturedStdout();
	EXPECT_NE(output.find("triangle.obj"), std::string::npos);
	auto* parent = Objects()->GetZobObject("Parent");
	ASSERT_NE(parent, nullptr);
	auto* component = parent->GetComponent<ZobComponentMesh>();
	ASSERT_NE(component, nullptr);
	EXPECT_EQ(component->GetMesh(), nullptr);
	EXPECT_EQ(DirectZob::GetInstance()->GetMeshManager()->GetNbMeshes(), 0);

	ASSERT_TRUE(std::filesystem::copy_file(
		"DirectZobEngine_unittests/fixtures/p0/triangle.obj", directory / "triangle.obj"));
	Load("scene.dzs");
	parent = Objects()->GetZobObject("Parent");
	ASSERT_NE(parent, nullptr);
	component = parent->GetComponent<ZobComponentMesh>();
	ASSERT_NE(component, nullptr);
	ASSERT_NE(component->GetMesh(), nullptr);
	EXPECT_EQ(component->GetMesh()->GetNbTriangles(), 1u);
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
	EXPECT_EQ(parent->GetChild("child"), nullptr);
	EXPECT_EQ(other->GetChild("child"), child);
	child->SetParent(parent);
	EXPECT_EQ(child->GetParent(), parent);
	EXPECT_EQ(child->GetWorldPosition(), before);
	EXPECT_EQ(other->GetChild("child"), nullptr);
	EXPECT_EQ(parent->GetChild("child"), child);
	parent->SetParent(child);
	EXPECT_NE(parent->GetParent(), child);
	parent->SetParent(parent);
	EXPECT_NE(parent->GetParent(), parent);
	EXPECT_EQ(child->GetParent(), parent);
	EXPECT_EQ(parent->GetChild("child"), child);
	const zobId parentId = parent->GetIdValue();
	const zobId childId = child->GetIdValue();
	Objects()->RemoveZobObject(parent);
	Objects()->DeleteMarkedObjects();
	EXPECT_EQ(Objects()->GetZobObject("parent"), nullptr);
	EXPECT_EQ(Objects()->GetZobObject("parent/child"), nullptr);
	EXPECT_EQ(ZobEntity::GetEntity<ZobObject>(parentId), nullptr);
	EXPECT_EQ(ZobEntity::GetEntity<ZobObject>(childId), nullptr);
	EXPECT_NE(Objects()->GetZobObject("other"), nullptr);
}

TEST_F(RegressionP0, DeletingAdjacentSubtreesRemovesBoth)
{
	std::string firstName = "first";
	std::string secondName = "second";
	std::string childName = "child";
	std::string survivorName = "survivor";
	auto* survivor = Objects()->CreateZobObject(nullptr, survivorName);
	auto* first = Objects()->CreateZobObject(nullptr, firstName);
	auto* second = Objects()->CreateZobObject(nullptr, secondName);
	auto* child = Objects()->CreateZobObject(second, childName);
	std::string nestedFirstName = "nested first";
	std::string nestedSecondName = "nested second";
	auto* nestedFirst = Objects()->CreateZobObject(survivor, nestedFirstName);
	auto* nestedSecond = Objects()->CreateZobObject(survivor, nestedSecondName);
	const zobId firstId = first->GetIdValue();
	const zobId secondId = second->GetIdValue();
	const zobId childId = child->GetIdValue();
	Objects()->RemoveZobObject(first);
	Objects()->RemoveZobObject(second);
	Objects()->RemoveZobObject(nestedFirst);
	Objects()->RemoveZobObject(nestedSecond);
	Objects()->DeleteMarkedObjects();
	EXPECT_EQ(Objects()->GetZobObject(firstName), nullptr);
	EXPECT_EQ(Objects()->GetZobObject(secondName), nullptr);
	EXPECT_EQ(ZobEntity::GetEntity<ZobObject>(firstId), nullptr);
	EXPECT_EQ(ZobEntity::GetEntity<ZobObject>(secondId), nullptr);
	EXPECT_EQ(ZobEntity::GetEntity<ZobObject>(childId), nullptr);
	EXPECT_EQ(Objects()->GetZobObject(survivorName), survivor);
	EXPECT_EQ(survivor->GetChild(nestedFirstName), nullptr);
	EXPECT_EQ(survivor->GetChild(nestedSecondName), nullptr);
}

TEST_F(RegressionP0, SaveAndLoadAssetUnderDifferentParents)
{
	Load("scene.dzs");
	auto* original = Objects()->GetZobObject("Parent");
	ASSERT_NE(original, nullptr);
	auto* originalChild = original->GetChild("Child");
	ASSERT_NE(originalChild, nullptr);
	std::string externalName = "external";
	auto* external = Objects()->CreateZobObject(nullptr, externalName);
	auto* car = ZobComponentFactory::CreateComponent(original, "Car", false);
	ASSERT_NE(car, nullptr);
	TiXmlElement references("Component");
	for (const auto& reference : { std::make_pair("Front left wheel", originalChild->ZobIdToString()),
		std::make_pair("Front right wheel", external->ZobIdToString()) })
	{
		TiXmlElement variable("Var");
		variable.SetAttribute("Name", reference.first);
		variable.SetAttribute("value", reference.second.c_str());
		references.InsertEndChild(variable);
	}
	car->GetVariablesExposer()->ReadNode(&references);
	auto referencedEntity = [](ZobComponent* component, const std::string& name) -> ZobEntity*
	{
		for (const auto& wrapper : *component->GetVariablesExposer()->GetWrappedVariables())
		{
			if (wrapper.name == name && wrapper.type == ZobVariablesExposer::eWrapperType_zobEntity)
				return wrapper.getEntity(wrapper.ptr);
		}
		return nullptr;
	};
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
	auto* importedCar = imported->GetComponent<ZobComponentCar>();
	ASSERT_NE(importedCar, nullptr);
	EXPECT_NE(importedCar->GetIdValue(), car->GetIdValue());
	EXPECT_EQ(referencedEntity(importedCar, "Front left wheel"), imported->GetChild("Child"));
	EXPECT_EQ(referencedEntity(importedCar, "Front right wheel"), external);
	auto* other = Objects()->CreateZobObject(nullptr, asset);
	auto* nested = SceneLoader::LoadAsset(other, Path(), "object.dza");
	ASSERT_NE(nested, nullptr);
	EXPECT_EQ(nested->GetParent(), other);
	ASSERT_NE(nested->GetChild("Child"), nullptr);
	EXPECT_NE(nested->GetIdValue(), imported->GetIdValue());
	auto* nestedCar = nested->GetComponent<ZobComponentCar>();
	ASSERT_NE(nestedCar, nullptr);
	EXPECT_NE(nestedCar->GetIdValue(), importedCar->GetIdValue());
	EXPECT_EQ(referencedEntity(nestedCar, "Front left wheel"), nested->GetChild("Child"));
	EXPECT_EQ(referencedEntity(nestedCar, "Front right wheel"), external);
	for (auto* copy : { imported, nested })
	{
		EXPECT_EQ(copy->GetLocalPosition(), original->GetLocalPosition());
		EXPECT_EQ(copy->GetChild("Child")->GetLocalPosition(), originalChild->GetLocalPosition());
		auto* mesh = copy->GetComponent<ZobComponentMesh>();
		ASSERT_NE(mesh, nullptr);
		EXPECT_TRUE(mesh->IsEnabled());
		ASSERT_NE(mesh->GetMesh(), nullptr);
		ASSERT_EQ(mesh->GetMesh()->GetNbTriangles(), 1u);
		const auto* material = mesh->GetMesh()->GetTriangles()->at(0).material;
		ASSERT_NE(material, nullptr);
		EXPECT_EQ(material->GetName(), "triangle.surface");
		ASSERT_NE(material->GetDiffuseTexture(), nullptr);
		EXPECT_EQ(material->GetDiffuseTexture()->GetWidth(), 1u);
		EXPECT_EQ(material->GetDiffuseTexture()->GetHeight(), 1u);
		ZobFilePath* file = nullptr;
		for (const auto& wrapper : *mesh->GetVariablesExposer()->GetWrappedVariables())
		{
			if (wrapper.name == "File" && wrapper.type == ZobVariablesExposer::eWrapperType_path)
				file = static_cast<ZobFilePath*>(wrapper.ptr);
		}
		ASSERT_NE(file, nullptr);
		EXPECT_EQ(file->GetName(), "triangle");
		EXPECT_EQ(file->GetFile(), "triangle.obj");
		EXPECT_FALSE(file->IsAbsolute());
		EXPECT_EQ(std::filesystem::path(file->GetFullPath()).lexically_normal(), directory / "triangle.obj");
		EXPECT_TRUE(file->IsValid());
	}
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

TEST_F(RegressionP0, DuplicateRemapsInternalReferencesAndKeepsExternalReferences)
{
	std::string carName = "car";
	std::string wheelName = "wheel";
	std::string externalName = "external";
	auto* car = Objects()->CreateZobObject(nullptr, carName);
	auto* wheel = Objects()->CreateZobObject(car, wheelName);
	auto* external = Objects()->CreateZobObject(nullptr, externalName);
	auto* component = ZobComponentFactory::CreateComponent(car, "Car", false);
	ASSERT_NE(component, nullptr);
	TiXmlElement references("Component");
	TiXmlElement internalReference("Var");
	internalReference.SetAttribute("Name", "Front left wheel");
	internalReference.SetAttribute("value", wheel->ZobIdToString().c_str());
	references.InsertEndChild(internalReference);
	TiXmlElement externalReference("Var");
	externalReference.SetAttribute("Name", "Front right wheel");
	externalReference.SetAttribute("value", external->ZobIdToString().c_str());
	references.InsertEndChild(externalReference);
	component->GetVariablesExposer()->ReadNode(&references);

	auto* duplicate = car->Duplicate();
	ASSERT_NE(duplicate, nullptr);
	auto* duplicateWheel = duplicate->GetChild("wheel");
	ASSERT_NE(duplicateWheel, nullptr);
	auto* duplicateComponent = duplicate->GetComponent<ZobComponentCar>();
	ASSERT_NE(duplicateComponent, nullptr);
	EXPECT_NE(duplicateComponent->GetIdValue(), component->GetIdValue());
	EXPECT_EQ(ZobEntity::GetEntity<ZobComponent>(component->GetIdValue()), component);
	EXPECT_EQ(ZobEntity::GetEntity<ZobComponent>(duplicateComponent->GetIdValue()), duplicateComponent);
	TiXmlElement saved("Component");
	duplicateComponent->GetVariablesExposer()->SaveUnderNode(&saved);
	const char* internalId = nullptr;
	const char* externalId = nullptr;
	for (auto* variable = saved.FirstChildElement("Var"); variable; variable = variable->NextSiblingElement("Var"))
	{
		const char* name = variable->Attribute("Name");
		if (name && std::string(name) == "Front left wheel")
			internalId = variable->Attribute("value");
		else if (name && std::string(name) == "Front right wheel")
			externalId = variable->Attribute("value");
	}
	ASSERT_NE(internalId, nullptr);
	ASSERT_NE(externalId, nullptr);
	EXPECT_EQ(std::string(internalId), duplicateWheel->ZobIdToString());
	EXPECT_EQ(std::string(externalId), external->ZobIdToString());

	const std::string expectedWheelId = duplicateWheel->ZobIdToString();
	const std::string expectedExternalId = external->ZobIdToString();
	const zobId expectedComponentId = duplicateComponent->GetIdValue();
	std::string path = Path();
	std::string filename = "duplicated-scene.dzs";
	SceneLoader::SaveScene(path, filename);
	ASSERT_TRUE(std::filesystem::is_regular_file(directory / filename));
	Load(filename);
	duplicate = Objects()->GetZobObject("car_duplicate");
	ASSERT_NE(duplicate, nullptr);
	duplicateComponent = duplicate->GetComponent<ZobComponentCar>();
	ASSERT_NE(duplicateComponent, nullptr);
	EXPECT_EQ(duplicateComponent->GetIdValue(), expectedComponentId);
	TiXmlElement reloaded("Component");
	duplicateComponent->GetVariablesExposer()->SaveUnderNode(&reloaded);
	internalId = nullptr;
	externalId = nullptr;
	for (auto* variable = reloaded.FirstChildElement("Var"); variable; variable = variable->NextSiblingElement("Var"))
	{
		const char* name = variable->Attribute("Name");
		if (name && std::string(name) == "Front left wheel")
			internalId = variable->Attribute("value");
		else if (name && std::string(name) == "Front right wheel")
			externalId = variable->Attribute("value");
	}
	ASSERT_NE(internalId, nullptr);
	ASSERT_NE(externalId, nullptr);
	EXPECT_EQ(std::string(internalId), expectedWheelId);
	EXPECT_EQ(std::string(externalId), expectedExternalId);
	duplicateWheel = duplicate->GetChild("wheel");
	external = Objects()->GetZobObject("external");
	ASSERT_NE(duplicateWheel, nullptr);
	ASSERT_NE(external, nullptr);
	for (const auto& wrapper : *duplicateComponent->GetVariablesExposer()->GetWrappedVariables())
	{
		if (wrapper.name == "Front left wheel" && wrapper.type == ZobVariablesExposer::eWrapperType_zobEntity)
			EXPECT_EQ(wrapper.getEntity(wrapper.ptr), duplicateWheel);
		else if (wrapper.name == "Front right wheel" && wrapper.type == ZobVariablesExposer::eWrapperType_zobEntity)
			EXPECT_EQ(wrapper.getEntity(wrapper.ptr), external);
	}
}

TEST_F(RegressionP0, ComponentReferenceCanBeLoadedAndSaved)
{
	std::string carName = "car";
	std::string spriteName = "sprite";
	auto* car = Objects()->CreateZobObject(nullptr, carName);
	auto* spriteObject = Objects()->CreateZobObject(car, spriteName);
	auto* carComponent = ZobComponentFactory::CreateComponent(car, "Car", false);
	auto* sprite = dynamic_cast<ZobComponentSprite*>(
		ZobComponentFactory::CreateComponent(spriteObject, "Sprite", false));
	ASSERT_NE(carComponent, nullptr);
	ASSERT_NE(sprite, nullptr);
	sprite->Set(ZobFilePath("pixel", Path(), "pixel.png", true));

	TiXmlElement references("Component");
	TiXmlElement reference("Var");
	reference.SetAttribute("Name", "test");
	reference.SetAttribute("value", sprite->ZobIdToString().c_str());
	references.InsertEndChild(reference);
	carComponent->GetVariablesExposer()->ReadNode(&references);

	auto savedSpriteId = [](ZobComponent* component)
	{
		TiXmlElement saved("Component");
		component->GetVariablesExposer()->SaveUnderNode(&saved);
		for (auto* variable = saved.FirstChildElement("Var"); variable;
			variable = variable->NextSiblingElement("Var"))
		{
			const char* name = variable->Attribute("Name");
			const char* value = variable->Attribute("value");
			if (name && std::string(name) == "test" && value)
				return std::string(value);
		}
		return std::string();
	};
	ASSERT_EQ(savedSpriteId(carComponent), sprite->ZobIdToString());

	TiXmlElement invalidReferences("Component");
	TiXmlElement invalidReference("Var");
	invalidReference.SetAttribute("Name", "test");
	invalidReference.SetAttribute("value", car->ZobIdToString().c_str());
	invalidReferences.InsertEndChild(invalidReference);
	testing::internal::CaptureStdout();
	carComponent->GetVariablesExposer()->ReadNode(&invalidReferences);
	const std::string error = testing::internal::GetCapturedStdout();
	EXPECT_NE(error.find("Incompatible entity"), std::string::npos);
	EXPECT_EQ(savedSpriteId(carComponent), sprite->ZobIdToString());
	carComponent->GetVariablesExposer()->ReadNode(&references);

	auto* duplicate = car->Duplicate();
	ASSERT_NE(duplicate, nullptr);
	auto* duplicateComponent = duplicate->GetComponent<ZobComponentCar>();
	ASSERT_NE(duplicateComponent, nullptr);
	auto* duplicateChild = duplicate->GetChild("sprite");
	ASSERT_NE(duplicateChild, nullptr);
	auto* duplicateSprite = duplicateChild->GetComponent<ZobComponentSprite>();
	ASSERT_NE(duplicateSprite, nullptr);
	EXPECT_NE(duplicateSprite->GetIdValue(), sprite->GetIdValue());
	EXPECT_EQ(savedSpriteId(duplicateComponent), duplicateSprite->ZobIdToString());
	const zobId originalSpriteId = sprite->GetIdValue();
	const zobId duplicateSpriteId = duplicateSprite->GetIdValue();

	std::string path = Path();
	std::string file = "component-reference.dzs";
	SceneLoader::SaveScene(path, file);
	ASSERT_TRUE(std::filesystem::is_regular_file(directory / file));
	Load(file);
	car = Objects()->GetZobObject("car");
	duplicate = Objects()->GetZobObject("car_duplicate");
	ASSERT_NE(car, nullptr);
	ASSERT_NE(duplicate, nullptr);
	carComponent = car->GetComponent<ZobComponentCar>();
	duplicateComponent = duplicate->GetComponent<ZobComponentCar>();
	ASSERT_NE(carComponent, nullptr);
	ASSERT_NE(duplicateComponent, nullptr);
	EXPECT_EQ(savedSpriteId(carComponent), std::to_string(originalSpriteId));
	EXPECT_EQ(savedSpriteId(duplicateComponent), std::to_string(duplicateSpriteId));

	SceneLoader::SceneSnapshot snapshot;
	ASSERT_TRUE(SceneLoader::CaptureSnapshot(snapshot));
	Objects()->RemoveZobObject(car);
	Objects()->DeleteMarkedObjects();
	ASSERT_TRUE(SceneLoader::RestoreSnapshot(snapshot));
	car = Objects()->GetZobObject("car");
	duplicate = Objects()->GetZobObject("car_duplicate");
	ASSERT_NE(car, nullptr);
	ASSERT_NE(duplicate, nullptr);
	carComponent = car->GetComponent<ZobComponentCar>();
	duplicateComponent = duplicate->GetComponent<ZobComponentCar>();
	ASSERT_NE(carComponent, nullptr);
	ASSERT_NE(duplicateComponent, nullptr);
	EXPECT_EQ(savedSpriteId(carComponent), std::to_string(originalSpriteId));
	EXPECT_EQ(savedSpriteId(duplicateComponent), std::to_string(duplicateSpriteId));
}

TEST_F(RegressionP0, DuplicateKeepsExternalComponentReference)
{
	std::string carName = "car";
	std::string spriteName = "external sprite";
	auto* car = Objects()->CreateZobObject(nullptr, carName);
	auto* spriteObject = Objects()->CreateZobObject(nullptr, spriteName);
	auto* carComponent = ZobComponentFactory::CreateComponent(car, "Car", false);
	auto* sprite = dynamic_cast<ZobComponentSprite*>(
		ZobComponentFactory::CreateComponent(spriteObject, "Sprite", false));
	ASSERT_NE(carComponent, nullptr);
	ASSERT_NE(sprite, nullptr);
	sprite->Set(ZobFilePath("pixel", Path(), "pixel.png", true));
	TiXmlElement references("Component");
	TiXmlElement reference("Var");
	reference.SetAttribute("Name", "test");
	reference.SetAttribute("value", sprite->ZobIdToString().c_str());
	references.InsertEndChild(reference);
	carComponent->GetVariablesExposer()->ReadNode(&references);
	auto* duplicate = car->Duplicate();
	ASSERT_NE(duplicate, nullptr);
	auto* duplicateComponent = duplicate->GetComponent<ZobComponentCar>();
	ASSERT_NE(duplicateComponent, nullptr);
	TiXmlElement saved("Component");
	duplicateComponent->GetVariablesExposer()->SaveUnderNode(&saved);
	const char* spriteId = nullptr;
	for (auto* variable = saved.FirstChildElement("Var"); variable;
		variable = variable->NextSiblingElement("Var"))
	{
		const char* name = variable->Attribute("Name");
		if (name && std::string(name) == "test")
			spriteId = variable->Attribute("value");
	}
	ASSERT_NE(spriteId, nullptr);
	EXPECT_EQ(std::string(spriteId), sprite->ZobIdToString());
}

TEST_F(RegressionP0, DeletingSubtreeClearsObjectAndComponentReferences)
{
	std::string carName = "car";
	std::string targetName = "target";
	std::string survivorName = "survivor";
	auto* car = Objects()->CreateZobObject(nullptr, carName);
	auto* target = Objects()->CreateZobObject(nullptr, targetName);
	auto* survivor = Objects()->CreateZobObject(nullptr, survivorName);
	auto* carComponent = ZobComponentFactory::CreateComponent(car, "Car", false);
	auto* sprite = ZobComponentFactory::CreateComponent(target, "Sprite", false);
	ASSERT_NE(carComponent, nullptr);
	ASSERT_NE(sprite, nullptr);
	TiXmlElement references("Component");
	for (const auto& reference : { std::make_pair("Front left wheel", target->ZobIdToString()),
		std::make_pair("Front right wheel", survivor->ZobIdToString()),
		std::make_pair("test", sprite->ZobIdToString()) })
	{
		TiXmlElement variable("Var");
		variable.SetAttribute("Name", reference.first);
		variable.SetAttribute("value", reference.second.c_str());
		references.InsertEndChild(variable);
	}
	carComponent->GetVariablesExposer()->ReadNode(&references);
	ZobObject** objectReference = nullptr;
	ZobObject** survivorReference = nullptr;
	ZobComponentSprite** componentReference = nullptr;
	for (const auto& wrapper : *carComponent->GetVariablesExposer()->GetWrappedVariables())
	{
		if (wrapper.name == "Front left wheel")
			objectReference = static_cast<ZobObject**>(wrapper.ptr);
		else if (wrapper.name == "Front right wheel")
			survivorReference = static_cast<ZobObject**>(wrapper.ptr);
		else if (wrapper.name == "test")
			componentReference = static_cast<ZobComponentSprite**>(wrapper.ptr);
	}
	ASSERT_NE(objectReference, nullptr);
	ASSERT_NE(survivorReference, nullptr);
	ASSERT_NE(componentReference, nullptr);
	ASSERT_EQ(*objectReference, target);
	ASSERT_EQ(*survivorReference, survivor);
	ASSERT_EQ(*componentReference, sprite);
	const zobId targetId = target->GetIdValue();
	const zobId spriteId = sprite->GetIdValue();
	Objects()->RemoveZobObject(target);
	Objects()->DeleteMarkedObjects();
	EXPECT_EQ(ZobEntity::GetEntity<ZobObject>(targetId), nullptr);
	EXPECT_EQ(ZobEntity::GetEntity<ZobComponent>(spriteId), nullptr);
	EXPECT_EQ(*objectReference, nullptr);
	EXPECT_EQ(*componentReference, nullptr);
	EXPECT_EQ(*survivorReference, survivor);
	std::string replacementName = "replacement";
	auto* replacement = Objects()->CreateZobObject(nullptr, replacementName);
	ASSERT_TRUE(replacement->ChangeId(targetId));
	carComponent->GetVariablesExposer()->Load(false);
	EXPECT_EQ(*objectReference, nullptr);
	EXPECT_EQ(*componentReference, nullptr);
	EXPECT_EQ(*survivorReference, survivor);
	SceneLoader::SceneSnapshot snapshot;
	EXPECT_TRUE(SceneLoader::CaptureSnapshot(snapshot));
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

	const auto workspace = directory / "sub folder";
	ASSERT_TRUE(std::filesystem::create_directory(workspace));
	SceneLoader::SetWorkSpace(workspace.generic_string() + "/");
	ZobFilePath absolute("mesh", Path(), "triangle.obj", true);
	ZobFilePath absoluteRestored;
	absoluteRestored.Unserialize(absolute.Serialize());
	EXPECT_EQ(absoluteRestored.GetName(), "mesh");
	EXPECT_EQ(absoluteRestored.GetFile(), "triangle.obj");
	EXPECT_TRUE(absoluteRestored.IsAbsolute());
	EXPECT_EQ(std::filesystem::path(absoluteRestored.GetFullPath()).lexically_normal(), directory / "triangle.obj");
	EXPECT_TRUE(absoluteRestored.IsValid());
}

TEST_F(RegressionP0, ReusingFilePathResolvesTheNewResource)
{
	SceneLoader::SetWorkSpace(Path());
	ZobFilePath path;
	path.Unserialize("mesh;./;triangle.obj;0");
	ASSERT_TRUE(path.IsValid());
	EXPECT_EQ(path.GetFullPath(), Path() + "./triangle.obj");
	path.LoadData();
	ASSERT_NE(path.GetData(), nullptr);
	ASSERT_GT(path.GetDataLength(), 0);
	path.Unserialize("missing;sub folder\\;missing.obj;0");
	EXPECT_EQ(path.GetData(), nullptr);
	EXPECT_EQ(path.GetDataLength(), 0);
	EXPECT_EQ(path.GetName(), "missing");
	EXPECT_EQ(path.GetPath(), "sub folder/");
	EXPECT_EQ(path.GetFile(), "missing.obj");
	EXPECT_EQ(path.GetFullPath(), Path() + "sub folder/missing.obj");
	EXPECT_FALSE(path.IsValid());
	path.Unserialize("image;./;pixel.png;0");
	ASSERT_TRUE(path.IsValid());
	path.LoadData();
	ASSERT_GT(path.GetDataLength(), 0);
	ASSERT_NE(path.GetData(), nullptr);
	EXPECT_EQ(static_cast<unsigned char>(path.GetData()[0]), 0x89);

	char borrowed[] = "borrowed";
	ZobFilePath memory("memory", borrowed, sizeof(borrowed));
	memory.Unserialize("image;./;pixel.png;0");
	EXPECT_EQ(memory.GetData(), nullptr);
	EXPECT_EQ(memory.GetDataLength(), 0);
	memory.LoadData();
	ASSERT_GT(memory.GetDataLength(), 0);
	ASSERT_NE(memory.GetData(), nullptr);
	EXPECT_EQ(static_cast<unsigned char>(memory.GetData()[0]), 0x89);
	EXPECT_STREQ(borrowed, "borrowed");
}

TEST_F(RegressionP0, ObjGeometryMaterialAndResourcesUnload)
{
	Load("scene.dzs");
	auto* object = Objects()->GetZobObject("Parent");
	ASSERT_NE(object, nullptr);
	auto* component = object->GetComponent<ZobComponentMesh>();
	ASSERT_NE(component, nullptr);
	const Mesh* mesh = component->GetMesh();
	ASSERT_NE(mesh, nullptr);
	ASSERT_EQ(mesh->GetNbVertices(), 3u);
	ASSERT_EQ(mesh->GetNbNormals(), 1u);
	ASSERT_EQ(mesh->GetNbUvs(), 3u);
	ASSERT_EQ(mesh->GetNbTriangles(), 1u);

	const Triangle& triangle = mesh->GetTriangles()->at(0);
	ASSERT_NE(triangle.va, nullptr);
	ASSERT_NE(triangle.vb, nullptr);
	ASSERT_NE(triangle.vc, nullptr);
	EXPECT_EQ(*triangle.va, ZobVector3(0, 0, 0));
	EXPECT_EQ(*triangle.vb, ZobVector3(1, 0, 0));
	EXPECT_EQ(*triangle.vc, ZobVector3(0, 1, 0));
	ASSERT_NE(triangle.na, nullptr);
	ASSERT_NE(triangle.nb, nullptr);
	ASSERT_NE(triangle.nc, nullptr);
	EXPECT_EQ(*triangle.na, ZobVector3(0, 0, 1));
	EXPECT_EQ(*triangle.nb, ZobVector3(0, 0, 1));
	EXPECT_EQ(*triangle.nc, ZobVector3(0, 0, 1));
	ASSERT_NE(triangle.ua, nullptr);
	ASSERT_NE(triangle.ub, nullptr);
	ASSERT_NE(triangle.uc, nullptr);
	EXPECT_FLOAT_EQ(triangle.ua->x, 0);
	EXPECT_FLOAT_EQ(triangle.ua->y, 0);
	EXPECT_FLOAT_EQ(triangle.ub->x, 1);
	EXPECT_FLOAT_EQ(triangle.ub->y, 0);
	EXPECT_FLOAT_EQ(triangle.uc->x, 0);
	EXPECT_FLOAT_EQ(triangle.uc->y, 1);
	ASSERT_NE(triangle.material, nullptr);
	EXPECT_EQ(triangle.material->GetName(), "triangle.surface");
	const ZobTexture* texture = triangle.material->GetDiffuseTexture();
	ASSERT_NE(texture, nullptr);
	EXPECT_EQ(texture->GetWidth(), 1u);
	EXPECT_EQ(texture->GetHeight(), 1u);
	ASSERT_EQ(texture->GetDataSize(), 4u);
	ASSERT_NE(texture->GetData(), nullptr);
	EXPECT_FLOAT_EQ(texture->GetData()[0], 1);
	EXPECT_FLOAT_EQ(texture->GetData()[1], 0);
	EXPECT_FLOAT_EQ(texture->GetData()[2], 0);
	EXPECT_FLOAT_EQ(texture->GetData()[3], 1);
	const std::string textureName = texture->GetName();
	ASSERT_EQ(DirectZob::GetInstance()->GetMaterialManager()->GetTexture(textureName), texture);

	SceneLoader::UnloadScene();
	EXPECT_EQ(DirectZob::GetInstance()->GetMeshManager()->GetNbMeshes(), 0);
	EXPECT_EQ(DirectZob::GetInstance()->GetMaterialManager()->GetNbMaterials(), 0);
	EXPECT_EQ(DirectZob::GetInstance()->GetMaterialManager()->GetTexture(textureName), nullptr);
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
	const auto original = directory / "original workspace";
	const auto moved = directory / "moved workspace";
	ASSERT_TRUE(std::filesystem::create_directory(original));
	ASSERT_TRUE(std::filesystem::copy_file(directory / "triangle.obj", original / "triangle.obj"));
	SceneLoader::SetWorkSpace(original.generic_string() + "/");
	ZobFilePath restored;
	restored.Unserialize("triangle;./;triangle.obj;0");
	ASSERT_TRUE(restored.IsValid());
	restored.LoadData();
	ASSERT_GT(restored.GetDataLength(), 0);
	std::filesystem::rename(original, moved);
	{
		std::ofstream replacement(moved / "triangle.obj", std::ios::binary | std::ios::trunc);
		ASSERT_TRUE(replacement.is_open());
		replacement << "new workspace contents";
		ASSERT_TRUE(replacement.good());
	}
	SceneLoader::SetWorkSpace(moved.generic_string() + "/");
	EXPECT_TRUE(restored.IsValid());
	EXPECT_EQ(restored.GetFullPath(), moved.generic_string() + "/./triangle.obj");
	EXPECT_EQ(restored.GetData(), nullptr);
	restored.LoadData();
	ASSERT_NE(restored.GetData(), nullptr);
	EXPECT_EQ(std::string(restored.GetData(), restored.GetDataLength()), "new workspace contents");

	const auto another = directory / "another workspace";
	ASSERT_TRUE(std::filesystem::create_directory(another));
	{
		std::ofstream replacement(another / "triangle.obj", std::ios::binary);
		ASSERT_TRUE(replacement.is_open());
		replacement << "another workspace";
		ASSERT_TRUE(replacement.good());
	}
	SceneLoader::SetWorkSpace(another.generic_string() + "/");
	restored.LoadData();
	ASSERT_NE(restored.GetData(), nullptr);
	EXPECT_EQ(std::string(restored.GetData(), restored.GetDataLength()), "another workspace");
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
	cameras->SwitchToNextAvailableCamera();
	cameras->UpdateAfter();
	EXPECT_EQ(cameras->GetCurrentCamera(), first);
	cameras->SwitchToNextAvailableCamera();
	cameras->UpdateAfter();
	EXPECT_EQ(cameras->GetCurrentCamera(), second);
	delete second;
	EXPECT_EQ(cameras->GetCurrentCamera(), first);
	EXPECT_EQ(cameras->GetCameras()->size(), 1u);
	EXPECT_EQ(cameras->GetCameras()->at(0), first);
	delete first;
	EXPECT_EQ(cameras->GetCurrentCamera(), nullptr);
	EXPECT_TRUE(cameras->GetCameras()->empty());
}

TEST_F(RegressionP0, CameraRemovalHandlesPendingSelections)
{
	Load("scene.dzs");
	auto* cameras = DirectZob::GetInstance()->GetCameraManager();
	auto* first = cameras->GetCurrentCamera();
	ASSERT_NE(first, nullptr);
	std::string secondName = "second";
	std::string thirdName = "third";
	auto* second = cameras->CreateCamera(secondName, Camera::eCamera_base, 45.0f, nullptr);
	auto* third = cameras->CreateCamera(thirdName, Camera::eCamera_base, 45.0f, nullptr);
	ASSERT_NE(second, nullptr);
	ASSERT_NE(third, nullptr);

	cameras->SetNextCamera(thirdName);
	delete first;
	EXPECT_EQ(cameras->GetCurrentCamera(), third);
	cameras->UpdateAfter();
	EXPECT_EQ(cameras->GetCurrentCamera(), third);

	cameras->SetNextCamera(secondName);
	delete second;
	cameras->UpdateAfter();
	EXPECT_EQ(cameras->GetCurrentCamera(), third);
	EXPECT_EQ(cameras->GetCameras()->size(), 1u);
}

TEST_F(RegressionP0, PendingCameraSelectionIsClearedWhenSceneUnloads)
{
	Load("scene.dzs");
	auto* cameras = DirectZob::GetInstance()->GetCameraManager();
	std::string name = "pending";
	ASSERT_NE(cameras->CreateCamera(name, Camera::eCamera_base, 45.0f, nullptr), nullptr);
	cameras->SetNextCamera(name);
	SceneLoader::NewScene(Path());
	ASSERT_TRUE(cameras->GetCameras()->empty());
	ASSERT_EQ(cameras->GetCurrentCamera(), nullptr);
	Load("scene.dzs");
	auto* loadedCamera = cameras->GetCurrentCamera();
	ASSERT_NE(loadedCamera, nullptr);
	cameras->UpdateAfter();
	EXPECT_EQ(cameras->GetCurrentCamera(), loadedCamera);
	EXPECT_EQ(loadedCamera->GetName(), "SceneCamera");
}

TEST_F(RegressionP0, SceneWithoutCameraWarnsAndCanRecover)
{
	auto* engine = DirectZob::GetInstance();
	engine->NewScene(Path());
	auto* cameras = engine->GetCameraManager();
	ASSERT_EQ(cameras->GetCurrentCamera(), nullptr);
	ASSERT_TRUE(cameras->GetCameras()->empty());

	const auto previousLogLevel = DirectZob::GetLogLevel();
	DirectZob::SetLogLevel(DirectZob::eDirectZobLogLevel_warning);
	testing::internal::CaptureStdout();
	const int result = engine->RunAFrame(nullptr, nullptr);
	cameras->SwitchToNextAvailableCamera();
	const std::string output = testing::internal::GetCapturedStdout();
	DirectZob::SetLogLevel(previousLogLevel);
	EXPECT_EQ(result, 0);
	EXPECT_NE(output.find("NO CAMERA TO RENDER SCENE"), std::string::npos);
	EXPECT_NE(output.find("no cameras are available"), std::string::npos);
	EXPECT_EQ(cameras->GetCurrentCamera(), nullptr);

	std::string name = "new camera";
	auto* camera = cameras->CreateCamera(name, Camera::eCamera_base, 45.0f, nullptr);
	ASSERT_NE(camera, nullptr);
	EXPECT_EQ(cameras->GetCurrentCamera(), camera);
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

TEST_F(RegressionP0, SceneSnapshotRestoresObjectsPropertiesAndActiveCamera)
{
	Load("scene.dzs");
	auto* parent = Objects()->GetZobObject("Parent");
	ASSERT_NE(parent, nullptr);
	auto* child = parent->GetChild("Child");
	ASSERT_NE(child, nullptr);
	const zobId parentId = parent->GetIdValue();
	const zobId childId = child->GetIdValue();
	parent->SetLocalPosition(1.234567f, 2.345678f, 3.456789f);
	child->SetVisible(false, false);
	auto* component = parent->GetComponent<ZobComponentMesh>();
	ASSERT_NE(component, nullptr);
	component->GetRenderOptions()->bTransparency = true;
	ASSERT_NE(component->GetMesh(), nullptr);
	component->SetVisible(false);
	ZobFilePath secondFile("other", Path(), "other.obj", true);
	auto* secondMesh = parent->LoadMesh(secondFile, false);
	ASSERT_NE(secondMesh, nullptr);
	ASSERT_NE(secondMesh->GetMesh(), nullptr);
	ASSERT_NE(secondMesh->GetMesh(), component->GetMesh());
	ASSERT_TRUE(secondMesh->GetMesh()->IsVisible());
	const zobId secondMeshId = secondMesh->GetIdValue();
	auto* car = ZobComponentFactory::CreateComponent(parent, "Car", false);
	ASSERT_NE(car, nullptr);
	TiXmlElement references("Component");
	TiXmlElement wheel("Var");
	wheel.SetAttribute("Name", "Front left wheel");
	wheel.SetAttribute("value", child->ZobIdToString().c_str());
	references.InsertEndChild(wheel);
	car->GetVariablesExposer()->ReadNode(&references);
	const zobId carId = car->GetIdValue();
	auto* cameras = DirectZob::GetInstance()->GetCameraManager();
	std::string cameraName = "second camera";
	auto* camera = cameras->CreateCamera(cameraName, Camera::eCamera_base, 53.123456f, nullptr);
	ASSERT_NE(camera, nullptr);
	const zobId cameraId = camera->GetIdValue();
	cameras->SetNextCamera(cameraName);
	cameras->UpdateAfter();

	SceneLoader::SceneSnapshot snapshot;
	ASSERT_TRUE(SceneLoader::CaptureSnapshot(snapshot));
	Objects()->RemoveZobObject(parent);
	Objects()->DeleteMarkedObjects();
	std::string addedName = "created during play";
	ASSERT_NE(Objects()->CreateZobObject(nullptr, addedName), nullptr);
	cameras->SetNextCamera("SceneCamera");
	cameras->UpdateAfter();

	ASSERT_TRUE(SceneLoader::RestoreSnapshot(snapshot));
	parent = Objects()->GetZobObject("Parent");
	ASSERT_NE(parent, nullptr);
	EXPECT_EQ(parent->GetIdValue(), parentId);
	EXPECT_FLOAT_EQ(parent->GetLocalPosition().x, 1.234567f);
	EXPECT_FLOAT_EQ(parent->GetLocalPosition().y, 2.345678f);
	EXPECT_FLOAT_EQ(parent->GetLocalPosition().z, 3.456789f);
	child = parent->GetChild("Child");
	ASSERT_NE(child, nullptr);
	EXPECT_EQ(child->GetIdValue(), childId);
	EXPECT_FALSE(child->IsVisible());
	component = parent->GetComponent<ZobComponentMesh>();
	ASSERT_NE(component, nullptr);
	EXPECT_TRUE(component->GetRenderOptions()->bTransparency);
	ASSERT_NE(component->GetMesh(), nullptr);
	EXPECT_FALSE(component->GetMesh()->IsVisible());
	secondMesh = ZobEntity::GetEntity<ZobComponentMesh>(secondMeshId);
	ASSERT_NE(secondMesh, nullptr);
	ASSERT_NE(secondMesh->GetMesh(), nullptr);
	EXPECT_TRUE(secondMesh->GetMesh()->IsVisible());
	car = parent->GetComponent<ZobComponentCar>();
	ASSERT_NE(car, nullptr);
	EXPECT_EQ(car->GetIdValue(), carId);
	TiXmlElement savedReferences("Component");
	car->GetVariablesExposer()->SaveUnderNode(&savedReferences);
	const char* wheelId = nullptr;
	for (auto* variable = savedReferences.FirstChildElement("Var"); variable;
		variable = variable->NextSiblingElement("Var"))
	{
		const char* name = variable->Attribute("Name");
		if (name && std::string(name) == "Front left wheel")
			wheelId = variable->Attribute("value");
	}
	ASSERT_NE(wheelId, nullptr);
	EXPECT_EQ(std::string(wheelId), child->ZobIdToString());
	EXPECT_EQ(Objects()->GetZobObject(addedName), nullptr);
	camera = cameras->GetCurrentCamera();
	ASSERT_NE(camera, nullptr);
	EXPECT_EQ(camera->GetIdValue(), cameraId);
	EXPECT_FLOAT_EQ(camera->GetFov(), 53.123456f);
}

TEST_F(RegressionP0, InvalidSceneSnapshotLeavesCurrentSceneUntouched)
{
	Load("scene.dzs");
	auto* original = Objects()->GetZobObject("Parent");
	ASSERT_NE(original, nullptr);
	SceneLoader::SceneSnapshot snapshot;
	testing::internal::CaptureStdout();
	const bool restored = SceneLoader::RestoreSnapshot(snapshot);
	const std::string output = testing::internal::GetCapturedStdout();
	EXPECT_FALSE(restored);
	EXPECT_NE(output.find("snapshot"), std::string::npos);
	EXPECT_EQ(Objects()->GetZobObject("Parent"), original);
}

TEST_F(RegressionP0, OrbitalCameraViewCanBeRestored)
{
	std::string name = "editor";
	auto* camera = DirectZob::GetInstance()->GetCameraManager()->CreateEditorCamera(
		name, Camera::eCamera_orbital_free, 45.0f, nullptr);
	ASSERT_NE(camera, nullptr);
	const Camera::OrbitalView expected{ ZobVector3(1, 2, 3), 30.0f, -20.0f, 15.0f };
	ASSERT_TRUE(camera->RestoreOrbitalView(expected));
	const ZobVector3 position = camera->GetWorldPosition();
	camera->Rotate(10, 5, 0);
	camera->Zoom(3);
	ASSERT_TRUE(camera->RestoreOrbitalView(expected));
	Camera::OrbitalView restored{};
	ASSERT_TRUE(camera->CaptureOrbitalView(restored));
	EXPECT_EQ(restored.center, expected.center);
	EXPECT_FLOAT_EQ(restored.rotationX, expected.rotationX);
	EXPECT_FLOAT_EQ(restored.rotationY, expected.rotationY);
	EXPECT_FLOAT_EQ(restored.distance, expected.distance);
	EXPECT_EQ(camera->GetWorldPosition(), position);
}

TEST_F(RegressionP0, PhysicsMovesDynamicBodyButNotStaticBody)
{
	std::string dynamicName = "dynamic";
	std::string staticName = "static";
	auto* dynamicObject = Objects()->CreateZobObject(nullptr, dynamicName);
	auto* staticObject = Objects()->CreateZobObject(nullptr, staticName);
	auto* physics = DirectZob::GetInstance()->GetPhysicsEngine();
	const auto bodiesWithObjects = physics->GetWorld()->getNbRigidBodies();
	auto* dynamicBody = dynamicObject->GetPhysicComponentNoConst()->GetRigidBody();
	auto* staticBody = staticObject->GetPhysicComponentNoConst()->GetRigidBody();
	dynamicBody->setType(reactphysics3d::BodyType::DYNAMIC);
	staticBody->setType(reactphysics3d::BodyType::STATIC);
	const float dynamicStart = dynamicBody->getTransform().getPosition().y;
	const float staticStart = staticBody->getTransform().getPosition().y;
	physics->ResetAccumulator();
	const float halfStep = 1.0f / 120.0f;
	physics->StartUpdatePhysic(halfStep);
	physics->WaitForUpdatePhysicEnd();
	EXPECT_FLOAT_EQ(dynamicBody->getTransform().getPosition().y, dynamicStart);
	physics->StartUpdatePhysic(halfStep);
	physics->WaitForUpdatePhysicEnd();
	EXPECT_LT(dynamicBody->getTransform().getPosition().y, dynamicStart);
	for (int i = 0; i < 60; ++i)
	{
		physics->StartUpdatePhysic(1.0f / 60.0f);
		physics->WaitForUpdatePhysicEnd();
	}
	EXPECT_LT(dynamicBody->getTransform().getPosition().y, dynamicStart);
	EXPECT_FLOAT_EQ(staticBody->getTransform().getPosition().y, staticStart);
	Objects()->RemoveZobObject(dynamicObject);
	Objects()->RemoveZobObject(staticObject);
	Objects()->DeleteMarkedObjects();
	EXPECT_EQ(physics->GetWorld()->getNbRigidBodies(), bodiesWithObjects - 2);
}

TEST_F(RegressionP0, PhysicsPausesAndResumesDuringFrames)
{
	Load("scene.dzs");
	auto* engine = DirectZob::GetInstance();
	ASSERT_NE(engine->GetCameraManager()->GetCurrentCamera(), nullptr);
	auto* world = engine->GetPhysicsEngine()->GetWorld();
	const auto initialBodies = world->getNbRigidBodies();
	std::string name = "falling";
	std::string staticName = "stationary";
	auto* object = Objects()->CreateZobObject(nullptr, name);
	auto* staticObject = Objects()->CreateZobObject(nullptr, staticName);
	object->SetWorldPosition(0, 100, 0);
	staticObject->SetWorldPosition(0, 200, 0);
	auto* body = object->GetPhysicComponentNoConst()->GetRigidBody();
	auto* staticBody = staticObject->GetPhysicComponentNoConst()->GetRigidBody();
	body->setType(reactphysics3d::BodyType::DYNAMIC);
	staticBody->setType(reactphysics3d::BodyType::STATIC);
	ASSERT_EQ(world->getNbRigidBodies(), initialBodies + 2);
	engine->RunAFrame(nullptr, nullptr);
	ASSERT_FLOAT_EQ(body->getTransform().getPosition().y, 100.0f);
	engine->StartPhysic();
	auto* physics = engine->GetPhysicsEngine();
	physics->ResetAccumulator();
	for (int i = 0; i < 30 && body->getTransform().getPosition().y >= 100.0f; ++i)
		engine->RunAFrame(nullptr, nullptr);
	const float beforePause = body->getTransform().getPosition().y;
	ASSERT_LT(beforePause, 100.0f);
	EXPECT_FLOAT_EQ(staticBody->getTransform().getPosition().y, 200.0f);

	engine->StopPhysic(false);
	for (int i = 0; i < 5; ++i)
		engine->RunAFrame(nullptr, nullptr);
	EXPECT_FLOAT_EQ(body->getTransform().getPosition().y, beforePause);
	EXPECT_FLOAT_EQ(staticBody->getTransform().getPosition().y, 200.0f);

	engine->StartPhysic();
	for (int i = 0; i < 30 && body->getTransform().getPosition().y >= beforePause; ++i)
		engine->RunAFrame(nullptr, nullptr);
	EXPECT_LT(body->getTransform().getPosition().y, beforePause);
	EXPECT_FLOAT_EQ(staticBody->getTransform().getPosition().y, 200.0f);
	engine->StopPhysic(true);
	Objects()->RemoveZobObject(object);
	Objects()->RemoveZobObject(staticObject);
	Objects()->DeleteMarkedObjects();
	EXPECT_EQ(world->getNbRigidBodies(), initialBodies);
}
