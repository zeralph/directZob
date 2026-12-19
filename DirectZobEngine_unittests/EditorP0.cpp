#include <wx/wx.h>
#include <wx/weakref.h>
#include <wx/choice.h>
#include <wx/textctrl.h>
#include <chrono>
#include <cmath>
#include <iostream>
#include <limits>
#include "../DirectZobEditorWx/MainWindowInterface.h"
#include "../DirectZobEditorWx/ZobEditorManager.h"
#include "../DirectZobEditorWx/ZobControls.h"
#include "../DirectZobEditorWx/Inspector.h"
#include "../DirectZobEngine/DirectZob.h"
#include "../DirectZobEngine/Managers/ZobObjectManager.h"
#include "../DirectZobEngine/Managers/ZobInputManager.h"
#include "../DirectZobEngine/ZobObjects/ZobObject.h"
#include "../DirectZobEngine/ZobPhysic/ZobPhysicComponent.h"
#include "../DirectZobEngine/Components/GraphicComponents/ZobComponentMesh.h"
#include "../DirectZobEngine/Mesh.h"

static int editorInspectorCallbacks = 0;
static void CountEditorInspectorCallback(zobId)
{
    ++editorInspectorCallbacks;
}

class EditorP0TestWindow : public MainWindowInterface
{
public:
    using MainWindowInterface::MainWindowInterface;

    void SetUp()
    {
        wxCommandEvent event;
        OnNew(event);
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        auto* objects = m_directZob->GetZobObjectManager();
        std::string keepName = "P0Keep";
        std::string deletedName = "P0Deleted";
        std::string parentName = "P0HistoryParent";
        auto* keep = objects->CreateZobObject(nullptr, keepName);
        auto* deleted = objects->CreateZobObject(nullptr, deletedName);
        auto* parent = objects->CreateZobObject(nullptr, parentName);
        keep->SetWorldPosition(0, 100, 0);
        keep->SetVisible(false, false);
        keepId = keep->GetIdValue();
        deletedId = deleted->GetIdValue();
        parentId = parent->GetIdValue();
    }

    bool Click(wxToggleButton* button)
    {
        wxCommandEvent event(wxEVT_TOGGLEBUTTON, button->GetId());
        event.SetEventObject(button);
        return button->GetEventHandler()->ProcessEvent(event);
    }

    bool Play() { return Click(m_Play); }
    bool Pause() { return Click(m_Pause); }
    bool Stop() { return Click(m_Stop); }

    bool TestObjectRemoval()
    {
        zobId parentId;
        zobId childId;
        {
            std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
            auto* objects = m_directZob->GetZobObjectManager();
            std::string parentName = "P0RemoveParent";
            std::string childName = "P0RemoveChild";
            auto* parent = objects->CreateZobObject(nullptr, parentName);
            auto* child = objects->CreateZobObject(parent, childName);
            parentId = parent->GetIdValue();
            childId = child->GetIdValue();
            if (!m_editor->SetSelectedObject(parent))
                return false;
        }
        wxCommandEvent event;
        OnTreeMenuRemove(event);
        {
            std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
            if (m_editor->GetSelectedObject() || ZobEntity::GetEntity<ZobObject>(parentId) ||
                ZobEntity::GetEntity<ZobObject>(childId))
                return false;
            auto* objects = m_directZob->GetZobObjectManager();
            std::string parentName = "P0ExternalParent";
            std::string childName = "P0ExternalChild";
            auto* parent = objects->CreateZobObject(nullptr, parentName);
            auto* child = objects->CreateZobObject(parent, childName);
            childId = child->GetIdValue();
            if (!m_editor->SetSelectedObject(child))
                return false;
            wxTextCtrl* focusedText = nullptr;
            for (auto* inspectorPanel : m_panelInspector->GetChildren())
            {
                for (auto* control : inspectorPanel->GetChildren())
                {
                    if (auto* text = dynamic_cast<wxTextCtrl*>(control))
                    {
                        focusedText = text;
                        break;
                    }
                }
            }
            if (!focusedText)
                return false;
            objects->RemoveZobObject(parent);
            objects->DeleteMarkedObjects();
            wxFocusEvent focus(wxEVT_KILL_FOCUS);
            focusedText->GetEventHandler()->ProcessEvent(focus);
            m_currentZobObjectInspector->ThreadSafeUpdate();
            return !m_editor->GetSelectedObject() && !ZobEntity::GetEntity<ZobObject>(childId);
        }
    }

    bool TestInspectorControls()
    {
        int signedValue = -4;
        uint unsignedValue = 0;
        int readOnlyValue = 7;
        float readOnlyFloat = 1.5f;
        float floatValue = 1.25f;
        std::string textValue = "before";
        ZobObject* reference = nullptr;
        ZobObject* owner;
        ZobObject* target;
        zobId incompatibleId = 0;
        ZobReferenceControl* referenceControl = nullptr;
        auto* panel = new wxPanel(this);
        auto* sizer = new wxBoxSizer(wxVERTICAL);
        panel->SetSizer(sizer);
        {
            std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
            auto* objects = m_directZob->GetZobObjectManager();
            std::string ownerName = "P0InspectorOwner";
            std::string targetName = "P0InspectorTarget";
            owner = objects->CreateZobObject(nullptr, ownerName);
            target = objects->CreateZobObject(nullptr, targetName);
            auto* incompatible = ZobComponentFactory::CreateComponent(target, "Rotator", false);
            incompatibleId = incompatible->GetIdValue();
            auto* exposer = owner->GetVariablesExposer();
            exposer->WrapVariable("Signed test", &signedValue, CountEditorInspectorCallback, false, true);
            exposer->WrapVariable("Unsigned test", &unsignedValue, CountEditorInspectorCallback, false, true);
            exposer->WrapVariable("Read only test", &readOnlyValue, nullptr, true, true);
            exposer->WrapEntity("Reference test", &reference, CountEditorInspectorCallback, false, true);
            exposer->WrapVariable("Float read only test", &readOnlyFloat, CountEditorInspectorCallback, true, true);
            exposer->WrapVariable("String test", &textValue, CountEditorInspectorCallback, false, true);
            exposer->WrapVariable("Float test", &floatValue, CountEditorInspectorCallback, false, true);
            for (const auto& variable : *exposer->GetWrappedVariables())
            {
                if (variable.name == "Signed test" || variable.name == "Unsigned test" || variable.name == "Read only test")
                    new ZobIntegerCtrl(&variable, sizer, panel);
                else if (variable.name == "Reference test")
                    referenceControl = new ZobReferenceControl(&variable, sizer, panel);
                else if (variable.name == "Float read only test")
                    new ZobFloatCtrl(&variable, sizer, panel);
                else if (variable.name == "String test")
                    new ZobStringCtrl(&variable, sizer, panel);
                else if (variable.name == "Float test")
                    new ZobFloatCtrl(&variable, sizer, panel);
            }
        }
        std::vector<wxTextCtrl*> texts;
        wxChoice* choice = nullptr;
        for (auto* child : panel->GetChildren())
        {
            if (auto* text = dynamic_cast<wxTextCtrl*>(child))
                texts.push_back(text);
            if (auto* candidate = dynamic_cast<wxChoice*>(child))
                choice = candidate;
        }
        bool ok = texts.size() == 6 && choice && referenceControl &&
            !texts[2]->IsEditable() && !texts[3]->IsEditable();
        editorInspectorCallbacks = 0;
        if (ok)
        {
            wxFocusEvent focus(wxEVT_KILL_FOCUS);
            texts[0]->ChangeValue("-42");
            wxCommandEvent signedEnter(wxEVT_TEXT_ENTER, texts[0]->GetId());
            texts[0]->GetEventHandler()->ProcessEvent(signedEnter);
            texts[0]->GetEventHandler()->ProcessEvent(focus);
            texts[1]->ChangeValue("4294967295");
            texts[1]->GetEventHandler()->ProcessEvent(focus);
            ok = signedValue == -42 && unsignedValue == std::numeric_limits<uint>::max() && editorInspectorCallbacks == 2;
            texts[1]->ChangeValue("-1");
            texts[1]->GetEventHandler()->ProcessEvent(focus);
            ok = ok && unsignedValue == std::numeric_limits<uint>::max() && editorInspectorCallbacks == 2;
            texts[3]->ChangeValue("7");
            texts[3]->GetEventHandler()->ProcessEvent(focus);
            ok = ok && readOnlyFloat == 1.5f && editorInspectorCallbacks == 2;
            texts[4]->ChangeValue("after");
            wxCommandEvent stringEnter(wxEVT_TEXT_ENTER, texts[4]->GetId());
            texts[4]->GetEventHandler()->ProcessEvent(stringEnter);
            ok = ok && textValue == "after" && editorInspectorCallbacks == 3;
            texts[5]->ChangeValue("3.5");
            wxCommandEvent floatEnter(wxEVT_TEXT_ENTER, texts[5]->GetId());
            texts[5]->GetEventHandler()->ProcessEvent(floatEnter);
            texts[5]->GetEventHandler()->ProcessEvent(focus);
            ok = ok && floatValue == 3.5f && editorInspectorCallbacks == 4;
            texts[5]->ChangeValue("");
            texts[5]->GetEventHandler()->ProcessEvent(floatEnter);
            texts[5]->ChangeValue("nan");
            texts[5]->GetEventHandler()->ProcessEvent(floatEnter);
            ok = ok && floatValue == 3.5f && texts[5]->GetValue() == "3.5" && editorInspectorCallbacks == 4;
            int targetIndex = wxNOT_FOUND;
            const std::string targetLabel = "P0InspectorTarget (" + target->ZobIdToString() + ")";
            for (unsigned int i = 0; i < choice->GetCount(); ++i)
            {
                if (choice->GetString(i).ToStdString() == targetLabel)
                    targetIndex = static_cast<int>(i);
                if (choice->GetString(i).ToStdString().find("(" + std::to_string(incompatibleId) + ")") != std::string::npos)
                    ok = false;
            }
            if (targetIndex == wxNOT_FOUND)
                ok = false;
            else
            {
                choice->SetSelection(targetIndex);
                wxCommandEvent selected(wxEVT_CHOICE, choice->GetId());
                selected.SetEventObject(choice);
                choice->GetEventHandler()->ProcessEvent(selected);
                ok = ok && reference == target && editorInspectorCallbacks == 5;
                choice->SetSelection(0);
                choice->GetEventHandler()->ProcessEvent(selected);
                ok = ok && reference == nullptr && editorInspectorCallbacks == 6;
                choice->SetSelection(targetIndex);
                choice->GetEventHandler()->ProcessEvent(selected);
                ok = ok && reference == target;
                {
                    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
                    ok = ok && m_history.Undo() && reference == nullptr;
                    ok = ok && m_history.Redo() && reference == target;
                }
            }
        }
        {
            std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
            auto* objects = m_directZob->GetZobObjectManager();
            objects->RemoveZobObject(target);
            objects->DeleteMarkedObjects();
            if (referenceControl)
                referenceControl->UpdateFromEngine();
            ok = ok && reference == nullptr && choice && choice->GetSelection() == 0;
            delete panel;
            objects->RemoveZobObject(owner);
            objects->DeleteMarkedObjects();
        }
        return ok;
    }

    bool TestInspectorTransforms()
    {
        auto* panel = new wxPanel(this);
        auto* sizer = new wxBoxSizer(wxVERTICAL);
        panel->SetSizer(sizer);
        ZobObject* object;
        ZobVector3Ctrl* positionControl = nullptr;
        {
            std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
            m_history.Clear();
            std::string name = "P0InspectorTransform";
            object = m_directZob->GetZobObjectManager()->CreateZobObject(nullptr, name);
            for (const auto& variable : *object->GetVariablesExposer()->GetWrappedVariables())
            {
                if (variable.name == "Position")
                    positionControl = new ZobVector3Ctrl(&variable, sizer, panel);
                else if (variable.name == "Scale")
                    new ZobVector3Ctrl(&variable, sizer, panel);
            }
        }
        std::vector<wxTextCtrl*> texts;
        for (auto* child : panel->GetChildren())
        {
            if (auto* text = dynamic_cast<wxTextCtrl*>(child))
                texts.push_back(text);
        }
        bool ok = texts.size() == 6 && positionControl;
        if (ok)
        {
            texts[0]->ChangeValue("12.5");
            wxCommandEvent enter(wxEVT_TEXT_ENTER, texts[0]->GetId());
            enter.SetEventObject(texts[0]);
            texts[0]->GetEventHandler()->ProcessEvent(enter);
            {
                std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
                ok = std::abs(object->GetLocalPosition().x - 12.5f) < 0.0001f;
            }
            texts[1]->ChangeValue("-3.25");
            wxFocusEvent focus(wxEVT_KILL_FOCUS);
            texts[1]->GetEventHandler()->ProcessEvent(focus);
            texts[2]->ChangeValue("nan");
            texts[2]->GetEventHandler()->ProcessEvent(focus);
            texts[5]->ChangeValue("2.5");
            wxCommandEvent scaleEnter(wxEVT_TEXT_ENTER, texts[5]->GetId());
            scaleEnter.SetEventObject(texts[5]);
            {
                std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
                texts[5]->GetEventHandler()->ProcessEvent(scaleEnter);
                ok = ok && std::abs(object->GetLocalPosition().y + 3.25f) < 0.0001f &&
                    object->GetLocalPosition().z == 0 && texts[2]->GetValue() == "0" &&
                    std::abs(object->GetPhysicComponent()->GetLocalScale().z - 2.5f) < 0.0001f;
                ok = ok && m_history.Undo() && object->GetPhysicComponent()->GetLocalScale().z == 1;
                ok = ok && m_history.Undo() && object->GetLocalPosition().y == 0;
                ok = ok && m_history.Undo() && object->GetLocalPosition().x == 0;
                ok = ok && !m_history.CanUndo() && m_history.CanRedo();
                ok = ok && m_history.Redo() && object->GetLocalPosition().x == 12.5f;
                ok = ok && m_history.Redo() && object->GetLocalPosition().y == -3.25f;
                ok = ok && m_history.Redo() && object->GetPhysicComponent()->GetLocalScale().z == 2.5f;
                ok = ok && !m_history.CanRedo() && m_history.Undo();
                texts[0]->ChangeValue("7.5");
                texts[0]->GetEventHandler()->ProcessEvent(enter);
                ok = ok && !m_history.CanRedo() && object->GetLocalPosition().x == 7.5f;
                object->SetLocalPosition(25, -3.25f, 0);
                positionControl->UpdateFromEngine();
                ok = ok && texts[0]->GetValue() == "25";
            }
        }
        {
            std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
            delete panel;
            auto* objects = m_directZob->GetZobObjectManager();
            objects->RemoveZobObject(object);
            objects->DeleteMarkedObjects();
        }
        return ok;
    }

    bool TestFocusedInspectorUndo()
    {
        auto* panel = new wxPanel(this);
        auto* sizer = new wxBoxSizer(wxVERTICAL);
        panel->SetSizer(sizer);
        ZobObject* object;
        {
            std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
            m_history.Clear();
            std::string name = "P0FocusedInspector";
            object = m_directZob->GetZobObjectManager()->CreateZobObject(nullptr, name);
            for (const auto& variable : *object->GetVariablesExposer()->GetWrappedVariables())
                if (variable.name == "Position")
                    new ZobVector3Ctrl(&variable, sizer, panel);
        }
        InspectorTextCtrl* text = nullptr;
        for (auto* child : panel->GetChildren())
        {
            text = dynamic_cast<InspectorTextCtrl*>(child);
            if (text)
                break;
        }
        bool ok = text != nullptr;
        if (ok)
        {
            panel->Layout();
            text->SetFocus();
            ok = wxWindow::FindFocus() == text;
            text->ChangeValue("7");
            wxKeyEvent typingUndo(wxEVT_CHAR_HOOK);
            typingUndo.m_keyCode = 'Z';
            typingUndo.SetMetaDown(true);
            OnKeyDown(typingUndo);
            ok = ok && typingUndo.GetSkipped() && object->GetLocalPosition().x == 0;
            wxCommandEvent enter(wxEVT_TEXT_ENTER, text->GetId());
            enter.SetEventObject(text);
            text->GetEventHandler()->ProcessEvent(enter);
            wxKeyEvent committedUndo(wxEVT_CHAR_HOOK);
            committedUndo.m_keyCode = 'Z';
            committedUndo.SetMetaDown(true);
            OnKeyDown(committedUndo);
            ok = ok && !committedUndo.GetSkipped() && object->GetLocalPosition().x == 0 &&
                m_history.CanRedo();
            wxKeyEvent redo(wxEVT_CHAR_HOOK);
            redo.m_keyCode = 'Z';
            redo.SetMetaDown(true);
            redo.SetShiftDown(true);
            OnKeyDown(redo);
            ok = ok && object->GetLocalPosition().x == 7;
            wxKeyEvent controlUndo(wxEVT_CHAR_HOOK);
            controlUndo.m_keyCode = 'Z';
            controlUndo.SetControlDown(true);
            OnKeyDown(controlUndo);
            wxKeyEvent controlRedo(wxEVT_CHAR_HOOK);
            controlRedo.m_keyCode = 'Y';
            controlRedo.SetControlDown(true);
            OnKeyDown(controlRedo);
            ok = ok && object->GetLocalPosition().x == 7 && !m_history.CanRedo();
        }
        {
            std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
            delete panel;
            auto* objects = m_directZob->GetZobObjectManager();
            objects->RemoveZobObject(object);
            objects->DeleteMarkedObjects();
        }
        return ok;
    }

    bool TestVisibilityHistory()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        m_history.Clear();
        auto* objects = m_directZob->GetZobObjectManager();
        std::string name = "P0Visibility";
        std::string childName = "P0VisibilityChild";
        auto* object = objects->CreateZobObject(nullptr, name);
        auto* child = objects->CreateZobObject(object, childName);
        static char triangle[] = "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
        ZobFilePath firstFile("P0VisibilityFirst.obj", triangle, sizeof(triangle) - 1);
        ZobFilePath secondFile("P0VisibilitySecond.obj", triangle, sizeof(triangle) - 1);
        auto* first = object->LoadMesh(firstFile, false);
        auto* second = object->LoadMesh(secondFile, false);
        bool ok = first && second && first->GetMesh() && second->GetMesh() &&
            first->GetMesh() != second->GetMesh() && m_editor->SetSelectedObject(object);
        if (ok)
        {
            first->SetVisible(false);
            wxCommandEvent event;
            OnTreeMenuShowHide(event);
            ok = !object->IsVisible() && child->IsVisible() && !first->GetMesh()->IsVisible() &&
                !second->GetMesh()->IsVisible() && m_history.Undo();
            ok = ok && object->IsVisible() && child->IsVisible() && !first->GetMesh()->IsVisible() &&
                second->GetMesh()->IsVisible() && m_history.Redo();
            ok = ok && !object->IsVisible() && !first->GetMesh()->IsVisible() &&
                !second->GetMesh()->IsVisible();
            second->SetVisible(true);
            ok = ok && !m_history.Undo() && !object->IsVisible() && second->GetMesh()->IsVisible();
            second->SetVisible(false);
            ok = ok && m_history.Undo() && object->IsVisible() &&
                !first->GetMesh()->IsVisible() && second->GetMesh()->IsVisible();
        }
        objects->RemoveZobObject(object);
        objects->DeleteMarkedObjects();
        return ok;
    }

    bool TestCreationHistory()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        m_history.Clear();
        auto* objects = m_directZob->GetZobObjectManager();
        std::string parentName = "P0CreationParent";
        std::string siblingName = "P0CreationSibling";
        std::string objectName = "P0Created";
        auto* parent = objects->CreateZobObject(nullptr, parentName);
        auto* sibling = objects->CreateZobObject(parent, siblingName);
        auto* object = objects->CreateZobObject(parent, objectName);
        const zobId id = object->GetIdValue();
        RecordObjectCreation(id);
        if (!m_history.CanUndo() || !m_editor->SetSelectedObject(object))
            return false;
        const ZobVariablesExposer::wrapperData* name = nullptr;
        for (const auto& variable : *object->GetVariablesExposer()->GetWrappedVariables())
        {
            if (variable.name == "Name")
                name = &variable;
        }
        if (!name)
            return false;
        auto before = m_history.Capture(*name);
        object->SetName("P0Renamed");
        if (before)
            m_history.Record(*before);
        wxCommandEvent event;
        OnUndo(event);
        bool ok = before && object->GetName() == objectName && m_history.UndoRemovalTarget() == id;

        ZobObject* reference = object;
        sibling->GetVariablesExposer()->WrapEntity("Creation reference", &reference, nullptr, false, false);
        m_editor->SetSelectedObject(nullptr);
        ok = ok && !m_history.Undo() && ZobEntity::GetEntity<ZobObject>(id) == object &&
            reference == object && m_history.UndoRemovalTarget() == id;
        reference = nullptr;
        std::string childName = "P0UnexpectedChild";
        auto* child = objects->CreateZobObject(object, childName);
        ok = ok && !m_history.Undo() && ZobEntity::GetEntity<ZobObject>(id) == object;
        delete child;
        ok = ok && m_editor->SetSelectedObject(object);
        OnUndo(event);
        ok = ok && !ZobEntity::GetEntity<ZobObject>(id) && !m_editor->GetSelectedObject() &&
            parent->GetNbChildren() == 1 && parent->GetChild(0) == sibling &&
            m_history.RedoRestorationTarget() == id;
        auto* collision = objects->CreateZobObjectWithId(nullptr, "P0Collision", id);
        ok = ok && collision && !m_history.Redo() && ZobEntity::GetEntity<ZobObject>(id) == collision &&
            m_history.RedoRestorationTarget() == id;
        delete collision;
        OnRedo(event);
        object = ZobEntity::GetEntity<ZobObject>(id);
        ok = ok && object && object->GetName() == objectName && object->GetParent() == parent &&
            m_editor->GetSelectedObject() == object && parent->GetChild(0) == sibling;
        OnRedo(event);
        ok = ok && object && object->GetName() == "P0Renamed";
        OnUndo(event);
        OnUndo(event);
        std::string branchName = "P0CreationBranch";
        auto* branch = objects->CreateZobObject(parent, branchName);
        const zobId branchId = branch->GetIdValue();
        RecordObjectCreation(branchId);
        ok = ok && !m_history.CanRedo() && m_history.UndoRemovalTarget() == branchId;
        OnUndo(event);
        ok = ok && !ZobEntity::GetEntity<ZobObject>(branchId);
        m_editor->SetSelectedObject(nullptr);
        objects->RemoveZobObject(parent);
        objects->DeleteMarkedObjects();
        m_history.Clear();
        return ok;
    }

    bool TestSimpleDeletionHistory()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        m_history.Clear();
        auto* objects = m_directZob->GetZobObjectManager();
        std::string parentName = "P0DeletionParent";
        std::string firstName = "P0DeletionFirst";
        std::string targetName = "P0DeletionTarget";
        std::string lastName = "P0DeletionLast";
        auto* parent = objects->CreateZobObject(nullptr, parentName);
        auto* first = objects->CreateZobObject(parent, firstName);
        auto* target = objects->CreateZobObject(parent, targetName);
        auto* last = objects->CreateZobObject(parent, lastName);
        objects->CreateEditorZobObject(parent);
        target->SetLocalPosition(2.5f, -3.25f, 4.75f);
        target->SetLocalRotation(12.5f, 27.5f, -31.0f, false);
        target->SetLocalScale(2, 3, 4);
        target->SetVisible(false, false);
        auto* physics = target->GetPhysicComponentNoConst();
        *physics->GetMassAddress() = 500;
        ZobPhysicComponent::UpdateProperties(target->GetIdValue());
        const zobId id = target->GetIdValue();
        const auto transform = m_history.CaptureTransform(id);
        if (!transform || !m_editor->SetSelectedObject(target))
            return false;
        wxCommandEvent event;
        OnTreeMenuRemove(event);
        bool ok = !ZobEntity::GetEntity<ZobObject>(id) && m_history.UndoRestorationTarget() == id;
        OnUndo(event);
        target = ZobEntity::GetEntity<ZobObject>(id);
        auto restoredTransform = m_history.CaptureTransform(id);
        ok = ok && target && restoredTransform && restoredTransform->value == transform->value &&
            !target->IsVisible() && target->GetParent() == parent &&
            *target->GetPhysicComponentNoConst()->GetMassAddress() == 500 &&
            target->GetPhysicComponentNoConst()->GetRigidBody()->getMass() == 500 &&
            m_editor->GetSelectedObject() == target;
        auto sceneOrder = [&]()
        {
            std::vector<zobId> result;
            for (auto* child : *parent->GetChildren())
                if (!child->IsEditorObject())
                    result.push_back(child->GetIdValue());
            return result;
        };
        const std::vector<zobId> originalOrder{first->GetIdValue(), id, last->GetIdValue()};
        ok = ok && sceneOrder() == originalOrder;
        OnRedo(event);
        ok = ok && !ZobEntity::GetEntity<ZobObject>(id) && m_history.CanUndo();
        OnUndo(event);
        target = ZobEntity::GetEntity<ZobObject>(id);
        ok = ok && target && sceneOrder() == originalOrder && !target->IsVisible();

        ZobObject* reference = target;
        first->GetVariablesExposer()->WrapEntity("Deletion reference", &reference, nullptr, false, false);
        OnTreeMenuRemove(event);
        ok = ok && !ZobEntity::GetEntity<ZobObject>(id) && reference == nullptr &&
            !m_history.CanUndo() && !m_history.CanRedo();
        m_editor->SetSelectedObject(nullptr);
        objects->RemoveZobObject(parent);
        objects->DeleteMarkedObjects();
        m_history.Clear();
        return ok;
    }

    bool TestSimpleDuplicationHistory()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        m_history.Clear();
        auto* objects = m_directZob->GetZobObjectManager();
        std::string parentName = "P0DuplicateParent";
        std::string sourceName = "P0DuplicateSource";
        auto* parent = objects->CreateZobObject(nullptr, parentName);
        auto* source = objects->CreateZobObject(parent, sourceName);
        source->SetLocalPosition(3, -2, 4);
        source->SetLocalRotation(5, 15, 25, false);
        source->SetLocalScale(2, 3, 4);
        if (!m_editor->SetSelectedObject(source))
            return false;
        wxCommandEvent event;
        OnTreeMenuDuplicate(event);
        auto* duplicate = m_editor->GetSelectedObject();
        if (!duplicate || duplicate == source)
            return false;
        const zobId id = duplicate->GetIdValue();
        const std::string name = duplicate->GetName();
        const auto transform = m_history.CaptureTransform(id);
        bool ok = transform && m_history.UndoRemovalTarget() == id;
        OnUndo(event);
        ok = ok && !ZobEntity::GetEntity<ZobObject>(id) && source->GetParent() == parent &&
            m_history.RedoRestorationTarget() == id;
        OnRedo(event);
        duplicate = ZobEntity::GetEntity<ZobObject>(id);
        const auto restored = m_history.CaptureTransform(id);
        ok = ok && duplicate && duplicate->GetName() == name && duplicate->GetParent() == parent &&
            restored && restored->value == transform->value && m_editor->GetSelectedObject() == duplicate;

        m_editor->SetSelectedObject(source);
        std::string childName = "P0DuplicateChild";
        auto* child = objects->CreateZobObject(source, childName);
        ZobFilePath meshFile("P0DuplicateMesh", "DirectZobEngine_unittests/fixtures/p0/", "other.obj", true);
        auto* mesh = child->LoadMesh(meshFile, false);
        ok = ok && mesh && mesh->GetMesh();
        OnTreeMenuDuplicate(event);
        auto* complexDuplicate = m_editor->GetSelectedObject();
        auto* duplicateChild = complexDuplicate ? complexDuplicate->GetChild(childName) : nullptr;
        auto* duplicateMesh = duplicateChild ? duplicateChild->GetComponent<ZobComponentMesh>() : nullptr;
        ok = ok && duplicateMesh && duplicateMesh->GetMesh() &&
            !m_history.CanUndo() && !m_history.CanRedo();
        m_editor->SetSelectedObject(nullptr);
        objects->RemoveZobObject(parent);
        objects->DeleteMarkedObjects();
        m_history.Clear();
        return ok;
    }

    bool TestReparentHistory()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        m_history.Clear();
        auto* objects = m_directZob->GetZobObjectManager();
        std::string firstName = "P0OldParent";
        std::string secondName = "P0NewParent";
        std::string siblingName = "P0Sibling";
        std::string sourceName = "P0Reparented";
        auto* first = objects->CreateZobObject(nullptr, firstName);
        auto* second = objects->CreateZobObject(nullptr, secondName);
        auto* previous = objects->CreateZobObject(first, siblingName);
        auto* source = objects->CreateZobObject(first, sourceName);
        auto* next = objects->CreateZobObject(first, siblingName);
        auto* destinationSibling = objects->CreateZobObject(second, siblingName);
        first->SetLocalPosition(4, 5, 6);
        first->SetLocalRotation(10, 20, 30, false);
        first->GetPhysicComponentNoConst()->SetLocalScale(2, 3, 4);
        second->SetLocalPosition(-3, 8, 1);
        second->SetLocalRotation(-20, 30, 15, false);
        second->GetPhysicComponentNoConst()->SetLocalScale(3, 2, 5);
        source->SetLocalPosition(1, 2, 3);
        source->SetLocalRotation(17, 26, 34, false);
        source->GetPhysicComponentNoConst()->SetLocalScale(1.5f, 0.8f, 1.1f);
        const auto initial = m_history.CaptureParent(source->GetIdValue(), second->GetIdValue());
        RefreshObjectTree();
        std::string destinationId = second->ZobIdToString();
        const auto destinationItem = SelectZobObjectInTree(m_treeNode->GetRootItem(), destinationId);
        bool ok = initial && destinationItem.IsOk() && m_editor->SetSelectedObject(source);
        if (ok)
        {
            m_dragSource = source->ZobIdToString();
            wxTreeEvent drop(wxEVT_TREE_END_DRAG, m_treeNode->GetId());
            drop.SetItem(destinationItem);
            OnEndDrag(drop);
            const auto final = m_history.CaptureParent(source->GetIdValue(), first->GetIdValue());
            ok = final && source->GetParent() == second && second->GetChild(0) == destinationSibling &&
                second->GetChild(1) == source && m_history.CanUndo();
            first->GetPhysicComponentNoConst()->SetLocalScale(0, 3, 4);
            ok = ok && !m_history.Undo() && source->GetParent() == second && m_history.CanUndo();
            first->GetPhysicComponentNoConst()->SetLocalScale(2, 3, 4);
            ok = ok && m_history.Undo() && source->GetParent() == first &&
                first->GetChild(0) == previous && first->GetChild(1) == source && first->GetChild(2) == next;
            auto restored = m_history.CaptureParent(source->GetIdValue(), second->GetIdValue());
            ok = ok && restored && restored->value == initial->value && m_history.Redo();
            restored = m_history.CaptureParent(source->GetIdValue(), first->GetIdValue());
            ok = ok && restored && restored->value == final->value && source->GetParent() == second &&
                second->GetChild(0) == destinationSibling && second->GetChild(1) == source;
            ok = ok && m_history.Undo();
            m_dragSource = first->ZobIdToString();
            RefreshObjectTree();
            std::string descendantId = source->ZobIdToString();
            wxTreeEvent invalidDrop(wxEVT_TREE_END_DRAG, m_treeNode->GetId());
            invalidDrop.SetItem(SelectZobObjectInTree(m_treeNode->GetRootItem(), descendantId));
            OnEndDrag(invalidDrop);
            ok = ok && first->GetParent() == objects->GetRootObject() && m_history.CanRedo() && m_history.Redo();
            RefreshObjectTree();
            destinationId = second->ZobIdToString();
            wxTreeEvent secondDrop(wxEVT_TREE_END_DRAG, m_treeNode->GetId());
            secondDrop.SetItem(SelectZobObjectInTree(m_treeNode->GetRootItem(), destinationId));
            m_dragSource = previous->ZobIdToString();
            OnEndDrag(secondDrop);
            ok = ok && previous->GetParent() == second && m_history.Undo() && previous->GetParent() == first &&
                m_history.Undo() && source->GetParent() == first &&
                first->GetChild(0) == previous && first->GetChild(1) == source && first->GetChild(2) == next &&
                m_history.Redo() && m_history.Redo() && previous->GetParent() == second &&
                m_editor->GetSelectedObject() == source;
            ok = ok && m_history.Undo();
            wxCommandEvent showHide;
            OnTreeMenuShowHide(showHide);
            ok = ok && !source->IsVisible() && !m_history.CanRedo();
        }
        objects->RemoveZobObject(first);
        objects->RemoveZobObject(second);
        objects->DeleteMarkedObjects();
        return ok;
    }

    bool TestGizmoHistory()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        m_history.Clear();
        auto* objects = m_directZob->GetZobObjectManager();
        std::string parentName = "P0GizmoParent";
        std::string childName = "P0GizmoChild";
        auto* parent = objects->CreateZobObject(nullptr, parentName);
        auto* child = objects->CreateZobObject(parent, childName);
        parent->SetLocalPosition(4, 5, 6);
        parent->SetLocalRotation(20, 30, 40, false);
        parent->GetPhysicComponentNoConst()->SetLocalScale(2, 3, 4);
        child->SetLocalPosition(1, 2, 3);
        child->SetLocalRotation(10, 25, 35, false);
        const ZobVariablesExposer::wrapperData* position = nullptr;
        for (const auto& variable : *child->GetVariablesExposer()->GetWrappedVariables())
        {
            if (variable.name == "Position")
                position = &variable;
        }
        auto beforePosition = position ? BeginPropertyEdit(*position) : std::nullopt;
        if (beforePosition)
        {
            static_cast<ZobVector3*>(position->ptr)->x = 2;
            position->callback(position->id);
            m_history.Record(*beforePosition);
        }
        const auto initial = m_history.CaptureTransform(child->GetIdValue());
        bool ok = beforePosition && initial && m_editor->SetSelectedObject(child);
        if (ok)
        {
            m_editor->m_modificatorData.m_moveObject = true;
            m_editor->BeginObjectMove();
            child->SetWorldPosition(12, 13, 14);
            child->SetWorldPosition(15, 16, 17);
            child->SetLocalOrientation(&ZobVector3::Vector3Y, 0.75f, true);
            const auto final = m_history.CaptureTransform(child->GetIdValue());
            wxMouseEvent release(wxEVT_LEFT_UP);
            m_editor->OnMouseUp(release);
            auto value = m_history.CaptureTransform(child->GetIdValue());
            ok = final && value && value->value == final->value && m_history.Undo();
            value = m_history.CaptureTransform(child->GetIdValue());
            ok = ok && value && value->value == initial->value && m_history.CanRedo();
            m_editor->m_modificatorData.m_moveObject = true;
            m_editor->BeginObjectMove();
            m_editor->OnMouseUp(release);
            ok = ok && m_history.CanRedo() && m_history.Undo() && !m_history.CanUndo() &&
                m_history.Redo() && m_history.Redo();
            value = m_history.CaptureTransform(child->GetIdValue());
            ok = ok && value && value->value == final->value && !m_history.CanRedo();
            m_editor->m_modificatorData.m_moveObject = true;
            m_editor->BeginObjectMove();
            child->SetLocalPosition(30, 40, 50);
            const auto interrupted = m_history.CaptureTransform(child->GetIdValue());
            wxMouseCaptureLostEvent lost;
            OnMouseCaptureLost(lost);
            ok = ok && interrupted && !m_editor->IsMovingObject() && m_history.Undo();
            value = m_history.CaptureTransform(child->GetIdValue());
            ok = ok && value && value->value == final->value && m_history.Redo();
            value = m_history.CaptureTransform(child->GetIdValue());
            ok = ok && value && value->value == interrupted->value;
        }
        objects->RemoveZobObject(parent);
        objects->DeleteMarkedObjects();
        return ok;
    }

    bool TestWireframeShortcut()
    {
        const auto hasKeyboardMapping = [](const gainput::InputMap* map, gainput::DeviceButtonId key)
        {
            gainput::DeviceButtonSpec bindings[8];
            const auto count = map->GetMappings(ZobInputManager::WireFrame, bindings, 8);
            for (size_t i = 0; i < count; ++i)
            {
                const auto* device = map->GetManager().GetDevice(bindings[i].deviceId);
                if (device && device->GetType() == gainput::InputDevice::DT_KEYBOARD &&
                    bindings[i].buttonId == key)
                    return true;
            }
            return false;
        };
        const auto* editorMap = m_directZob->GetInputManager()->GetMap();
        ZobInputManager gameInputs(64, 64, false);
        const auto* gameMap = gameInputs.GetMap();
        return !hasKeyboardMapping(editorMap, gainput::KeyW) &&
            hasKeyboardMapping(editorMap, gainput::KeyF5) &&
            hasKeyboardMapping(gameMap, gainput::KeyW) && hasKeyboardMapping(gameMap, gainput::KeyF5);
    }

    bool TestHistoryLimit()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        m_history.Clear();
        auto* object = ZobEntity::GetEntity<ZobObject>(keepId);
        const ZobVariablesExposer::wrapperData* position = nullptr;
        for (const auto& variable : *object->GetVariablesExposer()->GetWrappedVariables())
        {
            if (variable.name == "Position")
                position = &variable;
        }
        if (!position)
            return false;
        for (int i = 1; i <= 105; ++i)
        {
            auto before = m_history.Capture(*position);
            if (!before)
                return false;
            object->SetLocalPosition(static_cast<float>(i), 100, 0);
            m_history.Record(*before);
        }
        int undone = 0;
        while (m_history.CanUndo())
        {
            if (!m_history.Undo())
                return false;
            ++undone;
        }
        const bool ok = undone == 100 && object->GetLocalPosition().x == 5;
        m_history.Clear();
        object->SetLocalPosition(0, 100, 0);
        auto before = m_history.Capture(*position);
        object->SetLocalPosition(1, 100, 0);
        if (before)
            m_history.Record(*before);
        const ZobVariablesExposer::wrapperData* bodyType = nullptr;
        for (const auto& variable : *object->GetVariablesExposer()->GetWrappedVariables())
        {
            if (variable.name == "Body type")
                bodyType = &variable;
        }
        auto* physics = object->GetPhysicComponentNoConst();
        if (!bodyType || *physics->GetBodyTypeAddress() != ZobPhysicComponent::eRigidBody_static)
            return false;
        auto beforeBody = m_history.Capture(*bodyType);
        *physics->GetBodyTypeAddress() = ZobPhysicComponent::eRigidBody_kinematic;
        bodyType->callback(bodyType->id);
        if (beforeBody)
            m_history.Record(*beforeBody);
        auto beforeTransform = m_history.CaptureTransform(keepId);
        object->SetLocalRotation(13.7f, 23.5f, 31.2f, false);
        if (beforeTransform)
            m_history.Record(*beforeTransform);
        auto beforeParent = m_history.CaptureParent(keepId, parentId);
        object->SetParent(ZobEntity::GetEntity<ZobObject>(parentId));
        if (beforeParent)
            m_history.Record(*beforeParent);
        std::string visibilityName = "P0StopVisibility";
        auto* visibilityObject = m_directZob->GetZobObjectManager()->CreateZobObject(nullptr, visibilityName);
        ZobFilePath firstFile("P0StopTriangle", "DirectZobEngine_unittests/fixtures/p0/", "triangle.obj", true);
        ZobFilePath secondFile("P0StopOther", "DirectZobEngine_unittests/fixtures/p0/", "other.obj", true);
        auto* firstMesh = visibilityObject->LoadMesh(firstFile, false);
        auto* secondMesh = visibilityObject->LoadMesh(secondFile, false);
        if (!firstMesh || !secondMesh || !firstMesh->GetMesh() || !secondMesh->GetMesh())
            return false;
        visibilityId = visibilityObject->GetIdValue();
        firstMeshId = firstMesh->GetIdValue();
        secondMeshId = secondMesh->GetIdValue();
        firstMesh->SetVisible(false);
        auto beforeVisibility = m_history.CaptureVisibility(visibilityId);
        visibilityObject->SetVisible(false, false);
        if (beforeVisibility)
            m_history.Record(*beforeVisibility);
        return ok && before && beforeBody && beforeTransform && beforeParent && beforeVisibility &&
            m_history.Undo() && visibilityObject->IsVisible() && !firstMesh->GetMesh()->IsVisible() &&
            secondMesh->GetMesh()->IsVisible() && m_history.CanRedo();
    }

    bool TestHistoryColorAndBudget()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        std::string name = "P0HistoryValues";
        auto* objects = m_directZob->GetZobObjectManager();
        auto* object = objects->CreateZobObject(nullptr, name);
        ZobColor color(10, 20, 30, 40);
        std::string text;
        auto* exposer = object->GetVariablesExposer();
        exposer->WrapVariable("History color", &color, nullptr, false, true);
        exposer->WrapVariable("History text", &text, nullptr, false, true);
        const ZobVariablesExposer::wrapperData* colorVariable = nullptr;
        const ZobVariablesExposer::wrapperData* textVariable = nullptr;
        for (const auto& variable : *exposer->GetWrappedVariables())
        {
            if (variable.name == "History color")
                colorVariable = &variable;
            else if (variable.name == "History text")
                textVariable = &variable;
        }
        EditorHistory history;
        bool ok = colorVariable && textVariable;
        if (ok)
        {
            auto before = history.Capture(*colorVariable);
            color.Set(50, 60, 70, 80);
            if (before)
                history.Record(*before);
            ok = before && history.Undo() && color.GetAlpha() == 10 && color.GetRed() == 20 &&
                color.GetGreen() == 30 && color.GetBlue() == 40 &&
                std::abs(color.GetAlphaNormalized() - 10.0f / 255.0f) < 0.0001f &&
                std::abs(color.GetRedNormalized() - 20.0f / 255.0f) < 0.0001f &&
                std::abs(color.GetGreenNormalized() - 30.0f / 255.0f) < 0.0001f &&
                std::abs(color.GetBlueNormalized() - 40.0f / 255.0f) < 0.0001f &&
                history.Redo() && color.GetAlpha() == 50 && color.GetRed() == 60 &&
                color.GetGreen() == 70 && color.GetBlue() == 80;
            history.Clear();
            auto beforeText = history.Capture(*textVariable);
            text.assign(64 * 1024 * 1024 - 65536, 'x');
            if (beforeText)
                history.Record(*beforeText);
            ok = ok && beforeText && history.CanUndo() && history.Undo() && text.empty() &&
                history.Redo() && text.size() == 64 * 1024 * 1024 - 65536;
            history.Clear();
            std::string().swap(text);
            beforeText = history.Capture(*textVariable);
            text.assign(64 * 1024 * 1024, 'x');
            if (beforeText)
                history.Record(*beforeText);
            ok = ok && beforeText && !history.CanUndo() && !history.CanRedo() && text.size() == 64 * 1024 * 1024;
        }
        objects->RemoveZobObject(object);
        objects->DeleteMarkedObjects();
        return ok;
    }

    void SetDynamic()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        auto* object = ZobEntity::GetEntity<ZobObject>(keepId);
        object->GetPhysicComponentNoConst()->GetRigidBody()->setType(reactphysics3d::BodyType::DYNAMIC);
    }

    float Position()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        return ZobEntity::GetEntity<ZobObject>(keepId)->GetPhysicComponentNoConst()
            ->GetRigidBody()->getTransform().getPosition().y;
    }

    bool IsPlaying()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        return m_directZob->IsPhysicPlaying();
    }

    unsigned long FrameNumber()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        return m_directZob->GetFrameNumber();
    }

    bool ChangeScene()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        auto* objects = m_directZob->GetZobObjectManager();
        auto* keep = ZobEntity::GetEntity<ZobObject>(keepId);
        keep->SetVisible(true, false);
        *keep->GetPhysicComponentNoConst()->GetBodyTypeAddress() = ZobPhysicComponent::eRigidBody_dynamic;
        objects->RemoveZobObject(ZobEntity::GetEntity<ZobObject>(deletedId));
        objects->DeleteMarkedObjects();
        std::string addedName = "P0Added";
        auto* added = objects->CreateZobObject(nullptr, addedName);
        return keep->IsVisible() && !ZobEntity::GetEntity<ZobObject>(deletedId) && added;
    }

    bool Restored()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        auto* keep = ZobEntity::GetEntity<ZobObject>(keepId);
        auto* deleted = ZobEntity::GetEntity<ZobObject>(deletedId);
        if (!keep || !deleted)
            return false;
        const auto position = keep->GetLocalPosition();
        return !keep->IsVisible() && std::abs(position.x - 1.0f) < 0.0001f &&
            std::abs(position.y - 100.0f) < 0.0001f && std::abs(position.z) < 0.0001f &&
            !m_directZob->GetZobObjectManager()->GetZobObject("P0Added");
    }

    bool TestHistoryAfterStop()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        auto* keep = ZobEntity::GetEntity<ZobObject>(keepId);
        if (!keep)
            return false;
        auto* physics = keep->GetPhysicComponentNoConst();
        auto* parent = ZobEntity::GetEntity<ZobObject>(parentId);
        auto* visibilityObject = ZobEntity::GetEntity<ZobObject>(visibilityId);
        auto* firstMesh = ZobEntity::GetEntity<ZobComponentMesh>(firstMeshId);
        auto* secondMesh = ZobEntity::GetEntity<ZobComponentMesh>(secondMeshId);
        const auto check = [](bool condition, const char* step)
        {
            if (!condition)
                std::cerr << "History after Stop failed: " << step << std::endl;
            return condition;
        };
        return check(visibilityObject && firstMesh && firstMesh->GetMesh() && secondMesh &&
                secondMesh->GetMesh(), "visibility meshes") &&
            check(visibilityObject->IsVisible() && !firstMesh->GetMesh()->IsVisible() &&
                secondMesh->GetMesh()->IsVisible(), "visibility after stop") &&
            check(m_history.Redo() && !visibilityObject->IsVisible() &&
                !firstMesh->GetMesh()->IsVisible() && !secondMesh->GetMesh()->IsVisible(), "redo visibility after stop") &&
            check(m_history.Undo() && visibilityObject->IsVisible() &&
                !firstMesh->GetMesh()->IsVisible() && secondMesh->GetMesh()->IsVisible(), "undo visibility") &&
            check(parent && keep->GetParent() == parent, "parent") &&
            check(*physics->GetBodyTypeAddress() == ZobPhysicComponent::eRigidBody_kinematic &&
                physics->GetRigidBody()->getType() == reactphysics3d::BodyType::KINEMATIC, "body") &&
            check(m_history.CanUndo() && m_history.Undo(), "undo parent") &&
            check(keep->GetParent() == m_directZob->GetZobObjectManager()->GetRootObject(), "root") &&
            check(m_history.Undo(), "undo transform") && check(m_history.Undo(), "undo body") &&
            check(*physics->GetBodyTypeAddress() == ZobPhysicComponent::eRigidBody_static, "body undo") &&
            check(m_history.Undo() && keep->GetLocalPosition().x == 0, "undo position") &&
            check(m_history.Redo() && keep->GetLocalPosition().x == 1, "redo position") &&
            check(m_history.Redo() && *physics->GetBodyTypeAddress() == ZobPhysicComponent::eRigidBody_kinematic, "redo body") &&
            check(m_history.Redo(), "redo transform") &&
            check(m_history.Redo() && keep->GetParent() == parent, "redo parent") &&
            check(m_history.Redo() && !visibilityObject->IsVisible() &&
                !firstMesh->GetMesh()->IsVisible() && !secondMesh->GetMesh()->IsVisible(), "redo visibility");
    }

    bool PrepareCreationAfterStop()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        m_history.Clear();
        std::string name = "P0CreatedAfterStop";
        auto* object = m_directZob->GetZobObjectManager()->CreateZobObject(nullptr, name);
        creationId = object->GetIdValue();
        RecordObjectCreation(creationId);
        return m_history.UndoRemovalTarget() == creationId && m_editor->SetSelectedObject(object);
    }

    bool TestCreationAfterStop()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        auto* original = ZobEntity::GetEntity<ZobObject>(creationId);
        if (!original || m_editor->GetSelectedObject() != original || m_history.UndoRemovalTarget() != creationId)
            return false;
        wxCommandEvent event;
        OnUndo(event);
        if (ZobEntity::GetEntity<ZobObject>(creationId) || m_history.RedoRestorationTarget() != creationId)
            return false;
        OnRedo(event);
        auto* restored = ZobEntity::GetEntity<ZobObject>(creationId);
        return restored && restored->GetName() == "P0CreatedAfterStop" &&
            m_editor->GetSelectedObject() == restored;
    }

    bool PrepareDeletionAfterStop()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        m_history.Clear();
        std::string name = "P0DeletedAfterStop";
        auto* object = m_directZob->GetZobObjectManager()->CreateZobObject(nullptr, name);
        deletionId = object->GetIdValue();
        object->SetLocalPosition(3, 4, 5);
        if (!m_editor->SetSelectedObject(object))
            return false;
        wxCommandEvent event;
        OnTreeMenuRemove(event);
        return !ZobEntity::GetEntity<ZobObject>(deletionId) &&
            m_history.UndoRestorationTarget() == deletionId;
    }

    bool TestDeletionAfterStop()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        if (m_history.UndoRestorationTarget() != deletionId)
            return false;
        wxCommandEvent event;
        OnUndo(event);
        auto* restored = ZobEntity::GetEntity<ZobObject>(deletionId);
        if (!restored || restored->GetName() != "P0DeletedAfterStop" ||
            restored->GetLocalPosition() != ZobVector3(3, 4, 5) || m_editor->GetSelectedObject() != restored)
            return false;
        OnRedo(event);
        return !ZobEntity::GetEntity<ZobObject>(deletionId) &&
            m_history.UndoRestorationTarget() == deletionId;
    }

    bool PrepareDuplicationAfterStop()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        m_history.Clear();
        std::string name = "P0SourceAfterStop";
        auto* source = m_directZob->GetZobObjectManager()->CreateZobObject(nullptr, name);
        if (!m_editor->SetSelectedObject(source))
            return false;
        wxCommandEvent event;
        OnTreeMenuDuplicate(event);
        auto* duplicate = m_editor->GetSelectedObject();
        if (!duplicate || duplicate == source)
            return false;
        duplicationId = duplicate->GetIdValue();
        return m_history.UndoRemovalTarget() == duplicationId;
    }

    bool TestDuplicationAfterStop()
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        if (!ZobEntity::GetEntity<ZobObject>(duplicationId) ||
            m_history.UndoRemovalTarget() != duplicationId)
            return false;
        wxCommandEvent event;
        OnUndo(event);
        if (ZobEntity::GetEntity<ZobObject>(duplicationId) ||
            m_history.RedoRestorationTarget() != duplicationId)
            return false;
        OnRedo(event);
        auto* duplicate = ZobEntity::GetEntity<ZobObject>(duplicationId);
        return duplicate && duplicate->GetName() == "P0SourceAfterStop_duplicate" &&
            m_editor->GetSelectedObject() == duplicate;
    }

private:
    zobId keepId = 0;
    zobId deletedId = 0;
    zobId parentId = 0;
    zobId visibilityId = 0;
    zobId firstMeshId = 0;
    zobId secondMeshId = 0;
    zobId creationId = 0;
    zobId deletionId = 0;
    zobId duplicationId = 0;
};

class EditorP0TestApp : public wxApp
{
public:
    bool OnInit() override
    {
        engine = new DirectZob();
        engine->Init(nullptr, 64, 64, true);
        DirectZob::SetLogLevel(DirectZob::eDirectZobLogLevel_error);
        editor = new ZobEditorManager();
        window = new EditorP0TestWindow(engine, editor);
        window->SetUp();
        window->Show();
        if (!window->TestObjectRemoval() || !window->TestInspectorControls() ||
            !window->TestInspectorTransforms() || !window->TestHistoryColorAndBudget() ||
            !window->TestVisibilityHistory() || !window->TestCreationHistory() ||
            !window->TestSimpleDeletionHistory() || !window->TestSimpleDuplicationHistory() ||
            !window->TestReparentHistory() ||
            !window->TestGizmoHistory() || !window->TestWireframeShortcut())
        {
            Fail("object removal or inspector controls failed");
            return true;
        }
        Bind(wxEVT_TIMER, &EditorP0TestApp::Advance, this);
        timer.SetOwner(this);
        deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        timer.Start(20);
        return true;
    }

    int OnRun() override
    {
        wxApp::OnRun();
        return result;
    }

    int OnExit() override
    {
        timer.Stop();
        wxApp::OnExit();
        delete window.get();
        engine->Unload();
        delete engine;
        delete editor;
        return 0;
    }

private:
    void Fail(const char* message)
    {
        std::cerr << "Editor P0: " << message << std::endl;
        result = 1;
        timer.Stop();
        window->Close();
    }

    void Advance(wxTimerEvent&)
    {
        if (std::chrono::steady_clock::now() > deadline)
        {
            Fail("timed out waiting for simulation");
            return;
        }
        switch (phase)
        {
        case 0:
            if (!window->TestFocusedInspectorUndo() || !window->TestHistoryLimit())
                return Fail("focused inspector undo failed");
            if (!window->Play() || !window->IsPlaying())
                return Fail("Play did not start physics");
            window->SetDynamic();
            phase = 1;
            break;
        case 1:
            if (window->Position() >= 99.99f)
                break;
            if (!window->Pause() || window->IsPlaying())
                return Fail("Pause did not stop physics");
            pausedPosition = window->Position();
            pausedFrame = window->FrameNumber();
            pauseUntil = std::chrono::steady_clock::now() + std::chrono::milliseconds(200);
            phase = 2;
            break;
        case 2:
            if (std::chrono::steady_clock::now() < pauseUntil)
                break;
            if (window->Position() != pausedPosition)
                return Fail("physics advanced while paused");
            if (window->FrameNumber() <= pausedFrame)
                return Fail("no frames were rendered while paused");
            if (!window->ChangeScene())
                return Fail("could not modify the scene during simulation");
            if (!window->Play() || !window->IsPlaying())
                return Fail("Play did not resume physics");
            phase = 3;
            break;
        case 3:
            if (window->Position() >= pausedPosition)
                break;
            if (!window->Stop() || window->IsPlaying())
                return Fail("Stop did not stop physics");
            if (!window->Restored())
                return Fail("Stop did not restore the scene");
            if (!window->TestHistoryAfterStop())
                return Fail("undo history did not survive Play/Stop");
            if (!window->PrepareCreationAfterStop() || !window->Play() ||
                !window->Stop() || !window->TestCreationAfterStop())
                return Fail("creation history did not survive Play/Stop");
            if (!window->PrepareDeletionAfterStop() || !window->Play() ||
                !window->Stop() || !window->TestDeletionAfterStop())
                return Fail("deletion history did not survive Play/Stop");
            if (!window->PrepareDuplicationAfterStop() || !window->Play() ||
                !window->Stop() || !window->TestDuplicationAfterStop())
                return Fail("duplication history did not survive Play/Stop");
            std::cout << "Editor P0: Play/Pause/Stop passed" << std::endl;
            result = 0;
            timer.Stop();
            window->Close();
            break;
        }
    }

    DirectZob* engine = nullptr;
    ZobEditorManager* editor = nullptr;
    wxWeakRef<EditorP0TestWindow> window;
    wxTimer timer;
    std::chrono::steady_clock::time_point deadline;
    std::chrono::steady_clock::time_point pauseUntil;
    float pausedPosition = 0;
    unsigned long pausedFrame = 0;
    int phase = 0;
    int result = 1;
};

wxIMPLEMENT_APP(EditorP0TestApp);
