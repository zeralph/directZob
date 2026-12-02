#include <wx/wx.h>
#include <wx/weakref.h>
#include <chrono>
#include <cmath>
#include <iostream>
#include "../DirectZobEditorWx/MainWindowInterface.h"
#include "../DirectZobEditorWx/ZobEditorManager.h"
#include "../DirectZobEngine/DirectZob.h"
#include "../DirectZobEngine/Managers/ZobObjectManager.h"
#include "../DirectZobEngine/ZobObjects/ZobObject.h"
#include "../DirectZobEngine/ZobPhysic/ZobPhysicComponent.h"

class EditorP0TestWindow : public MainWindowInterface
{
public:
    using MainWindowInterface::MainWindowInterface;

    void SetUp()
    {
        wxCommandEvent event;
        OnNew(event);
        std::lock_guard<std::mutex> lock(m_engineMutex);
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

    void SetDynamic()
    {
        std::lock_guard<std::mutex> lock(m_engineMutex);
        auto* object = ZobEntity::GetEntity<ZobObject>(keepId);
        object->GetPhysicComponentNoConst()->GetRigidBody()->setType(reactphysics3d::BodyType::DYNAMIC);
    }

    float Position()
    {
        std::lock_guard<std::mutex> lock(m_engineMutex);
        return ZobEntity::GetEntity<ZobObject>(keepId)->GetPhysicComponentNoConst()
            ->GetRigidBody()->getTransform().getPosition().y;
    }

    bool IsPlaying()
    {
        std::lock_guard<std::mutex> lock(m_engineMutex);
        return m_directZob->IsPhysicPlaying();
    }

    unsigned long FrameNumber()
    {
        std::lock_guard<std::mutex> lock(m_engineMutex);
        return m_directZob->GetFrameNumber();
    }

    bool ChangeScene()
    {
        std::lock_guard<std::mutex> lock(m_engineMutex);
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
        std::lock_guard<std::mutex> lock(m_engineMutex);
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
