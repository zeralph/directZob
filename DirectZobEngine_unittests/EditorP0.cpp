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
#include "../DirectZobEngine/ZobObjects/ZobObject.h"
#include "../DirectZobEngine/ZobPhysic/ZobPhysicComponent.h"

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
        auto* keep = objects->CreateZobObject(nullptr, keepName);
        auto* deleted = objects->CreateZobObject(nullptr, deletedName);
        keep->SetWorldPosition(0, 100, 0);
        keep->SetVisible(false, false);
        keepId = keep->GetIdValue();
        deletedId = deleted->GetIdValue();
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
        return !keep->IsVisible() && std::abs(position.x) < 0.0001f &&
            std::abs(position.y - 100.0f) < 0.0001f && std::abs(position.z) < 0.0001f &&
            !m_directZob->GetZobObjectManager()->GetZobObject("P0Added");
    }

private:
    zobId keepId = 0;
    zobId deletedId = 0;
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
        if (!window->TestObjectRemoval() || !window->TestInspectorControls() || !window->TestInspectorTransforms())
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
