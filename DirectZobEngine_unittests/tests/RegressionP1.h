#pragma once

#include <limits>
#include "RegressionP0.h"

class RegressionP1 : public RegressionP0
{
};

static int p1CallbackCount = 0;
static zobId p1CallbackId = 0;

static void CountP1Callback(zobId id)
{
	++p1CallbackCount;
	p1CallbackId = id;
}

TEST_F(RegressionP1, UnknownComponentReportsErrorWithoutAddingComponent)
{
	std::string name = "component owner";
	auto* owner = Objects()->CreateZobObject(nullptr, name);
	ASSERT_NE(owner, nullptr);
	const auto count = owner->GetComponents()->size();
	testing::internal::CaptureStdout();
	auto* component = ZobComponentFactory::CreateComponent(owner, "UnknownP1Component", false);
	const std::string output = testing::internal::GetCapturedStdout();
	EXPECT_EQ(component, nullptr);
	EXPECT_EQ(owner->GetComponents()->size(), count);
	EXPECT_NE(output.find("UnknownP1Component"), std::string::npos);
	EXPECT_NE(output.find("component owner"), std::string::npos);

	TiXmlElement node("Component");
	node.SetAttribute("Type", "UnknownP1Component");
	testing::internal::CaptureStdout();
	component = ZobComponentFactory::CreateComponent(owner, &node);
	const std::string xmlOutput = testing::internal::GetCapturedStdout();
	EXPECT_EQ(component, nullptr);
	EXPECT_EQ(owner->GetComponents()->size(), count);
	EXPECT_NE(xmlOutput.find("UnknownP1Component"), std::string::npos);
}

TEST_F(RegressionP1, SceneComponentTypesAreCreatedInitializedAndDestroyed)
{
	using Factory = ZobComponentFactory;
	const std::pair<const char*, Factory::eComponentType> types[] = {
		{ "Mesh", Factory::eComponent_mesh },
		{ "Text", Factory::eComponent_hudText },
		{ "PhysicMesh", Factory::eComponent_physicMesh },
		{ "Sprite", Factory::eComponent_sprite },
		{ "PhysicBox", Factory::eComponent_physicBox },
		{ "PhysicSphere", Factory::eComponent_physicSphere },
		{ "Rotator", Factory::eComponent_rotator },
		{ "Car", Factory::eComponent_car },
		{ "Image", Factory::eComponent_hudImage },
		{ "Bullet", Factory::eComponent_bullet },
		{ "canon", Factory::eComponent_canon },
		{ "PhysicCapsule", Factory::eComponent_physicCapsule }
	};
	for (const auto& entry : types)
	{
		SCOPED_TRACE(entry.first);
		std::string name = std::string("owner ") + entry.first;
		auto* owner = Objects()->CreateZobObject(nullptr, name);
		ASSERT_NE(owner, nullptr);
		TiXmlElement node("Component");
		node.SetAttribute("Type", entry.first);
		TiXmlElement enabled("Var");
		enabled.SetAttribute("Name", "Enabled");
		enabled.SetAttribute("value", "0");
		node.InsertEndChild(enabled);
		auto* component = Factory::CreateComponent(owner, &node);
		ASSERT_NE(component, nullptr);
		EXPECT_EQ(component->GetZobObject(), owner);
		EXPECT_EQ(component->GetComponentType(), entry.second);
		ASSERT_EQ(owner->GetComponents()->size(), 1u);
		EXPECT_EQ(owner->GetComponents()->front(), component);
		component->Init(nullptr);
		EXPECT_FALSE(component->IsEnabled());
		const zobId id = component->GetIdValue();
		EXPECT_EQ(ZobEntity::GetEntity<ZobComponent>(id), component);
		Objects()->RemoveZobObject(owner);
		Objects()->DeleteMarkedObjects();
		EXPECT_EQ(ZobEntity::GetEntity<ZobComponent>(id), nullptr);
	}
}

TEST_F(RegressionP1, SceneComponentPropertiesSurviveInitialization)
{
	struct PropertyCase
	{
		const char* component;
		const char* property;
		const char* value;
		ZobVariablesExposer::eWrapperType type;
	};
	const PropertyCase cases[] = {
		{ "Mesh", "Transparent", "True", ZobVariablesExposer::eWrapperType_bool },
		{ "Text", "X", "0.375", ZobVariablesExposer::eWrapperType_float },
		{ "PhysicMesh", "Trigger", "True", ZobVariablesExposer::eWrapperType_bool },
		{ "Sprite", "Lighting", "Flat", ZobVariablesExposer::eWrapperType_enum },
		{ "PhysicBox", "Trigger", "True", ZobVariablesExposer::eWrapperType_bool },
		{ "PhysicSphere", "Radius", "2.5", ZobVariablesExposer::eWrapperType_float },
		{ "Rotator", "Rotate X", "2.5", ZobVariablesExposer::eWrapperType_float },
		{ "Car", "Mass", "2.5", ZobVariablesExposer::eWrapperType_float },
		{ "Image", "X", "0.375", ZobVariablesExposer::eWrapperType_float },
		{ "Bullet", "Speed", "2.5", ZobVariablesExposer::eWrapperType_float },
		{ "canon", "Speed", "2.5", ZobVariablesExposer::eWrapperType_float },
		{ "PhysicCapsule", "Radius", "2.5", ZobVariablesExposer::eWrapperType_float }
	};
	for (const auto& entry : cases)
	{
		SCOPED_TRACE(entry.component);
		std::string name = std::string("properties ") + entry.component;
		auto* owner = Objects()->CreateZobObject(nullptr, name);
		TiXmlElement node("Component");
		node.SetAttribute("Type", entry.component);
		TiXmlElement variable("Var");
		variable.SetAttribute("Name", entry.property);
		variable.SetAttribute("value", entry.value);
		node.InsertEndChild(variable);
		auto* component = ZobComponentFactory::CreateComponent(owner, &node);
		ASSERT_NE(component, nullptr);
		component->Init(nullptr);
		const auto& variables = *component->GetVariablesExposer()->GetWrappedVariables();
		const ZobVariablesExposer::wrapperData* property = nullptr;
		for (const auto& candidate : variables)
		{
			if (candidate.name == entry.property)
				property = &candidate;
		}
		ASSERT_NE(property, nullptr);
		ASSERT_EQ(property->type, entry.type);
		if (entry.type == ZobVariablesExposer::eWrapperType_bool)
			EXPECT_TRUE(*static_cast<bool*>(property->ptr));
		else if (entry.type == ZobVariablesExposer::eWrapperType_float)
			EXPECT_NEAR(*static_cast<float*>(property->ptr), std::stof(entry.value), 0.00001f);
		else
			EXPECT_EQ(*static_cast<Triangle::RenderOptions::eLightMode*>(property->ptr),
				Triangle::RenderOptions::eLightMode_flat);
		Objects()->RemoveZobObject(owner);
		Objects()->DeleteMarkedObjects();
	}
}

TEST_F(RegressionP1, ExposedValuesRoundTripAndCallbacks)
{
	std::string name = "target";
	auto* target = Objects()->CreateZobObject(nullptr, name);
	const zobId ownerId = target->GetIdValue();
	bool enabled = true;
	int number = -42;
	float amount = 12.375f;
	std::string text = "P1 value";
	ZobVector3 position(1.25f, -2.5f, 3.75f);
	ZobColor color(255, 25, 50, 75);
	ZobObject* reference = target;
	int readOnly = 13;
	ZobVariablesExposer exposer(ownerId);
	exposer.WrapVariable("Enabled", &enabled, nullptr, false, true);
	exposer.WrapVariable("Number", &number, CountP1Callback, false, true);
	exposer.WrapVariable("Amount", &amount, nullptr, false, true);
	exposer.WrapVariable("Text", &text, nullptr, false, true);
	exposer.WrapVariable("Position", &position, nullptr, false, true);
	exposer.WrapVariable("Color", &color, nullptr, false, true);
	exposer.WrapEntity("Reference", &reference, nullptr, false, true);
	exposer.WrapVariable("Read only", &readOnly, nullptr, true, false);

	const auto& variables = *exposer.GetWrappedVariables();
	ASSERT_EQ(variables.size(), 8u);
	EXPECT_EQ(variables[0].type, ZobVariablesExposer::eWrapperType_bool);
	EXPECT_EQ(variables[1].type, ZobVariablesExposer::eWrapperType_int);
	EXPECT_EQ(variables[2].type, ZobVariablesExposer::eWrapperType_float);
	EXPECT_EQ(variables[3].type, ZobVariablesExposer::eWrapperType_string);
	EXPECT_EQ(variables[4].type, ZobVariablesExposer::eWrapperType_ZobVector3);
	EXPECT_EQ(variables[5].type, ZobVariablesExposer::eWrapperType_zobColor);
	EXPECT_EQ(variables[6].type, ZobVariablesExposer::eWrapperType_zobEntity);
	EXPECT_TRUE(variables[6].acceptsEntity(nullptr));
	EXPECT_TRUE(variables[6].acceptsEntity(target));
	auto* component = ZobComponentFactory::CreateComponent(target, "Rotator", false);
	ASSERT_NE(component, nullptr);
	EXPECT_FALSE(variables[6].acceptsEntity(component));
	EXPECT_EQ(reference, target);
	EXPECT_TRUE(variables[7].bReadOnly);
	EXPECT_FALSE(variables[7].bSave);
	TiXmlElement saved("Object");
	exposer.SaveUnderNode(&saved);

	enabled = false;
	number = 0;
	amount = 0;
	text = "changed";
	position = ZobVector3(0, 0, 0);
	color.Set(0, 0, 0, 0);
	reference = nullptr;
	readOnly = 99;
	p1CallbackCount = 0;
	exposer.ReadNode(&saved);
	EXPECT_TRUE(enabled);
	EXPECT_EQ(number, -42);
	EXPECT_NEAR(amount, 12.375f, 0.0005f);
	EXPECT_EQ(text, "P1 value");
	EXPECT_NEAR(position.x, 1.25f, 0.00001f);
	EXPECT_NEAR(position.y, -2.5f, 0.00001f);
	EXPECT_NEAR(position.z, 3.75f, 0.00001f);
	EXPECT_EQ(color.GetRawValue(), ZobColor(255, 25, 50, 75).GetRawValue());
	EXPECT_EQ(reference, target);
	EXPECT_EQ(readOnly, 99);
	EXPECT_EQ(p1CallbackCount, 0);
	exposer.Load(true);
	EXPECT_EQ(p1CallbackCount, 1);
	EXPECT_EQ(p1CallbackId, ownerId);
}

enum class P1Mode { Off = 0, Special = 7 };

TEST_F(RegressionP1, NonContiguousEnumMetadataAndZeroRoundTrip)
{
	P1Mode mode = P1Mode::Off;
	P1Mode values[] = { P1Mode::Off, P1Mode::Special };
	const char* names[] = { "Off", "Special" };
	ZobVariablesExposer exposer(1);
	exposer.WrapEnum("Mode", &mode, 2, values, names, nullptr, false, false, true);
	const auto& variable = exposer.GetWrappedVariables()->at(0);
	EXPECT_FALSE(variable.bReadOnly);
	EXPECT_EQ(variable.enumValues.size(), 2u);
	EXPECT_EQ(variable.enumNames.size(), 2u);
	if (variable.enumValues.size() >= 2 && variable.enumNames.size() >= 2)
	{
		EXPECT_EQ(variable.enumValues[0], 0);
		EXPECT_EQ(variable.enumValues[1], 7);
		EXPECT_EQ(variable.enumNames[0], "Off");
		EXPECT_EQ(variable.enumNames[1], "Special");
	}
	TiXmlElement saved("Object");
	exposer.SaveUnderNode(&saved);
	mode = P1Mode::Special;
	exposer.ReadNode(&saved);
	EXPECT_EQ(mode, P1Mode::Off);
	mode = P1Mode::Special;
	TiXmlElement savedSpecial("Object");
	exposer.SaveUnderNode(&savedSpecial);
	mode = P1Mode::Off;
	exposer.ReadNode(&savedSpecial);
	EXPECT_EQ(mode, P1Mode::Special);

	ZobVariablesExposer readOnly(1);
	readOnly.WrapEnum("Mode", &mode, 2, values, names, nullptr, false, true, true);
	EXPECT_TRUE(readOnly.GetWrappedVariables()->at(0).bReadOnly);
}

TEST_F(RegressionP1, UnsignedValuesRoundTripAndRejectInvalidInput)
{
	uint value = std::numeric_limits<uint>::max();
	ZobVariablesExposer exposer(1);
	exposer.WrapVariable("Unsigned", &value, nullptr, false, true);
	ASSERT_EQ(exposer.GetWrappedVariables()->size(), 1u);
	EXPECT_EQ(exposer.GetWrappedVariables()->at(0).type, ZobVariablesExposer::eWrapperType_uint);
	for (const uint expected : { 0u, std::numeric_limits<uint>::max() })
	{
		value = expected;
		TiXmlElement saved("Object");
		exposer.SaveUnderNode(&saved);
		value = 1;
		exposer.ReadNode(&saved);
		EXPECT_EQ(value, expected);
	}
	for (const char* invalid : { "-1", "4294967296", "12garbage" })
	{
		value = 42;
		TiXmlElement input("Object");
		TiXmlElement variable("Var");
		variable.SetAttribute("Name", "Unsigned");
		variable.SetAttribute("value", invalid);
		input.InsertEndChild(variable);
		testing::internal::CaptureStdout();
		exposer.ReadNode(&input);
		const std::string output = testing::internal::GetCapturedStdout();
		EXPECT_EQ(value, 42u);
		EXPECT_NE(output.find("Invalid unsigned value"), std::string::npos);
	}
}

TEST_F(RegressionP1, SharedMaterialSurvivesObjectRemoval)
{
	Load("scene.dzs");
	auto* original = Objects()->GetZobObject("Parent");
	ASSERT_NE(original, nullptr);
	auto* firstMesh = original->GetComponent<ZobComponentMesh>();
	ASSERT_NE(firstMesh, nullptr);
	ASSERT_NE(firstMesh->GetMesh(), nullptr);
	ASSERT_EQ(firstMesh->GetMesh()->GetNbTriangles(), 1u);
	const auto* sharedMaterial = firstMesh->GetMesh()->GetTriangles()->at(0).material;
	ASSERT_NE(sharedMaterial, nullptr);
	ASSERT_NE(sharedMaterial->GetDiffuseTexture(), nullptr);

	std::string name = "second mesh";
	auto* second = Objects()->CreateZobObject(nullptr, name);
	ZobFilePath file("triangle", "./", "triangle.obj", false);
	auto* secondMesh = second->LoadMesh(file, false);
	ASSERT_NE(secondMesh, nullptr);
	ASSERT_NE(secondMesh->GetMesh(), nullptr);
	ASSERT_EQ(secondMesh->GetMesh()->GetNbTriangles(), 1u);
	EXPECT_EQ(secondMesh->GetMesh()->GetTriangles()->at(0).material, sharedMaterial);

	Objects()->RemoveZobObject(original);
	Objects()->DeleteMarkedObjects();
	ASSERT_EQ(secondMesh->GetMesh()->GetNbTriangles(), 1u);
	EXPECT_EQ(secondMesh->GetMesh()->GetTriangles()->at(0).material, sharedMaterial);
	EXPECT_EQ(sharedMaterial->GetName(), "triangle.surface");
	EXPECT_EQ(sharedMaterial->GetDiffuseTexture()->GetWidth(), 1u);
	SceneLoader::UnloadScene();
	EXPECT_EQ(DirectZob::GetInstance()->GetMeshManager()->GetNbMeshes(), 0);
	EXPECT_EQ(DirectZob::GetInstance()->GetMaterialManager()->GetNbMaterials(), 0);
}

TEST_F(RegressionP1, ReparentPreservesWorldTransformUnderScaledParents)
{
	std::string firstName = "first parent";
	std::string secondName = "second parent";
	std::string childName = "child";
	auto* first = Objects()->CreateZobObject(nullptr, firstName);
	auto* second = Objects()->CreateZobObject(nullptr, secondName);
	auto* child = Objects()->CreateZobObject(first, childName);
	first->SetLocalPosition(10, 0, 0);
	first->SetLocalRotation(0, 0, 90, false);
	first->SetLocalScale(2, 2, 2);
	second->SetLocalPosition(-2, 3, 0);
	second->SetLocalRotation(0, 0, -90, false);
	second->SetLocalScale(4, 4, 4);
	child->SetLocalPosition(1, 0, 0);
	child->SetLocalScale(1, 2, 1);
	const auto beforePosition = child->GetWorldPosition();
	const auto beforeRotation = child->GetPhysicComponent()->GetWorldTransform().getOrientation();
	const auto beforeScale = child->GetWorldScale();
	EXPECT_NEAR(beforePosition.x, 10.0f, 0.0001f);
	EXPECT_NEAR(beforePosition.y, 2.0f, 0.0001f);
	EXPECT_NEAR(beforeScale.x, 2.0f, 0.0001f);
	EXPECT_NEAR(beforeScale.y, 4.0f, 0.0001f);
	EXPECT_NEAR(beforeScale.z, 2.0f, 0.0001f);

	child->SetParent(second);
	const auto afterPosition = child->GetWorldPosition();
	const auto afterRotation = child->GetPhysicComponent()->GetWorldTransform().getOrientation();
	const auto afterScale = child->GetWorldScale();
	EXPECT_EQ(child->GetParent(), second);
	EXPECT_NEAR(afterPosition.x, beforePosition.x, 0.0001f);
	EXPECT_NEAR(afterPosition.y, beforePosition.y, 0.0001f);
	EXPECT_NEAR(afterPosition.z, beforePosition.z, 0.0001f);
	const float rotationDot = beforeRotation.x * afterRotation.x + beforeRotation.y * afterRotation.y +
		beforeRotation.z * afterRotation.z + beforeRotation.w * afterRotation.w;
	EXPECT_NEAR(std::abs(rotationDot), 1.0f, 0.00001f);
	EXPECT_NEAR(afterScale.x, beforeScale.x, 0.0001f);
	EXPECT_NEAR(afterScale.y, beforeScale.y, 0.0001f);
	EXPECT_NEAR(afterScale.z, beforeScale.z, 0.0001f);
	EXPECT_NEAR(child->GetLocalPosition().x, 0.25f, 0.0001f);
	EXPECT_NEAR(child->GetLocalPosition().y, 3.0f, 0.0001f);
	EXPECT_NEAR(child->GetLocalPosition().z, 0.0f, 0.0001f);
	const auto localRotation = child->GetPhysicComponent()->GetLocalTransform().getOrientation();
	EXPECT_NEAR(std::abs(localRotation.z), 1.0f, 0.00001f);
	EXPECT_NEAR(localRotation.w, 0.0f, 0.00001f);
	EXPECT_NEAR(child->GetLocalScale().x, 0.5f, 0.0001f);
	EXPECT_NEAR(child->GetLocalScale().y, 1.0f, 0.0001f);
	EXPECT_NEAR(child->GetLocalScale().z, 0.5f, 0.0001f);

	std::string path = Path();
	std::string file = "reparented.dzs";
	SceneLoader::SaveScene(path, file);
	Load(file);
	child = Objects()->GetZobObject("second parent/child");
	ASSERT_NE(child, nullptr);
	const auto reloadedRotation = child->GetPhysicComponent()->GetWorldTransform().getOrientation();
	const float reloadedDot = beforeRotation.x * reloadedRotation.x + beforeRotation.y * reloadedRotation.y +
		beforeRotation.z * reloadedRotation.z + beforeRotation.w * reloadedRotation.w;
	EXPECT_NEAR(std::abs(reloadedDot), 1.0f, 0.00001f);
	EXPECT_NEAR(child->GetWorldPosition().x, beforePosition.x, 0.0001f);
	EXPECT_NEAR(child->GetWorldPosition().y, beforePosition.y, 0.0001f);
	EXPECT_NEAR(child->GetWorldScale().x, beforeScale.x, 0.0001f);
	EXPECT_NEAR(child->GetWorldScale().y, beforeScale.y, 0.0001f);
	EXPECT_NEAR(child->GetWorldScale().z, beforeScale.z, 0.0001f);
}

TEST_F(RegressionP1, WorldSettersConvertToLocalTransform)
{
	std::string parentName = "parent";
	std::string childName = "child";
	auto* parent = Objects()->CreateZobObject(nullptr, parentName);
	auto* child = Objects()->CreateZobObject(parent, childName);
	parent->SetLocalPosition(10, 0, 0);
	parent->SetLocalRotation(0, 0, 90, false);
	parent->SetLocalScale(2, 2, 2);
	child->SetWorldPosition(8, 4, 6);
	child->SetWorldRotation(0, 0, 0);
	child->SetWorldScale(4, 6, 8);
	EXPECT_NEAR(child->GetWorldPosition().x, 8.0f, 0.0001f);
	EXPECT_NEAR(child->GetWorldPosition().y, 4.0f, 0.0001f);
	EXPECT_NEAR(child->GetWorldPosition().z, 6.0f, 0.0001f);
	EXPECT_NEAR(child->GetLocalPosition().x, 2.0f, 0.0001f);
	EXPECT_NEAR(child->GetLocalPosition().y, 1.0f, 0.0001f);
	EXPECT_NEAR(child->GetLocalPosition().z, 3.0f, 0.0001f);
	EXPECT_NEAR(child->GetLocalScale().x, 2.0f, 0.0001f);
	EXPECT_NEAR(child->GetLocalScale().y, 3.0f, 0.0001f);
	EXPECT_NEAR(child->GetLocalScale().z, 4.0f, 0.0001f);
	const auto worldRotation = child->GetPhysicComponent()->GetWorldTransform().getOrientation();
	EXPECT_NEAR(std::abs(worldRotation.w), 1.0f, 0.00001f);
	const auto localRotation = child->GetPhysicComponent()->GetLocalTransform().getOrientation();
	EXPECT_NEAR(std::abs(localRotation.z), std::sqrt(0.5f), 0.00001f);
	EXPECT_NEAR(std::abs(localRotation.w), std::sqrt(0.5f), 0.00001f);
}

TEST_F(RegressionP1, ReparentRejectsZeroScaleParent)
{
	std::string parentName = "parent";
	std::string childName = "child";
	std::string zeroName = "zero scale";
	auto* parent = Objects()->CreateZobObject(nullptr, parentName);
	auto* child = Objects()->CreateZobObject(parent, childName);
	auto* zero = Objects()->CreateZobObject(nullptr, zeroName);
	child->SetLocalPosition(1, 2, 3);
	zero->SetLocalScale(1, 0, 1);
	DirectZob::SetLogLevel(DirectZob::eDirectZobLogLevel_warning);
	testing::internal::CaptureStdout();
	child->SetParent(zero);
	const std::string output = testing::internal::GetCapturedStdout();
	DirectZob::SetLogLevel(DirectZob::eDirectZobLogLevel_error);
	EXPECT_NE(output.find("zero world scale"), std::string::npos);
	EXPECT_EQ(child->GetParent(), parent);
	EXPECT_EQ(parent->GetChild("child"), child);
	EXPECT_EQ(zero->GetChild("child"), nullptr);
	EXPECT_FLOAT_EQ(child->GetLocalPosition().x, 1);
	EXPECT_FLOAT_EQ(child->GetLocalPosition().y, 2);
	EXPECT_FLOAT_EQ(child->GetLocalPosition().z, 3);
}
