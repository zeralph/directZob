#include <wx/filedlg.h>
#include <wx/stdpaths.h>
#include <wx/wfstream.h>
#include <wx/dcclient.h>
#include <wx/dcbuffer.h>
#include <wx/dc.h>
#include <wx/display.h>
#include <wx/fileconf.h>
#include <wx/log.h>
#include <wx/msgdlg.h>
#include <wx/textentry.h>
#include <wx/thread.h>
#include <filesystem>
#include "MainWindowInterface.h"
#include "MainWindow.h"
#include "ZobEditorManager.h"
#include "../DirectZobEngine/DirectZob.h"
#include "../DirectZobEngine/Managers/ZobObjectManager.h"
#include "../DirectZobEngine/ZobObjects/ZobObject.h"
#include "../DirectZobEngine/Managers/CameraManager.h"
#include "../DirectZobEngine/Managers/LightManager.h"
#include "../DirectZobEngine/Types.h"
#include "../DirectZobEngine/Components/ZobComponentFactory.h"
#include "../DirectZobEngine/SceneLoader.h"
#include "../DirectZobEngine/Misc/ZobVariablesExposer.h"
#include "Inspector.h"
#include "ZobControls.h"


MainWindowInterface* MainWindowInterface::m_singleton = NULL;

MainWindowInterface::MainWindowInterface(DirectZob* dz, ZobEditorManager* dze) : MainWindow(NULL, -1, "DirectZob editor", wxDefaultPosition, wxSize(958, 648), wxDEFAULT_FRAME_STYLE | wxTAB_TRAVERSAL)
{
    wxString configDir = wxStandardPaths::Get().GetConfigDir();
    //m_config.;
    m_directZob = dz;
    m_editor = dze;
    m_singleton = this;
    m_currentZobObjectInspector = new Inspector(m_panelInspector);
    m_EngineInspector = new Inspector(m_panelEngine);
    m_EngineInspector->Set(DirectZob::GetInstance()->GetEngine()->GetVariablesExposer());
    m_SceneInspector = new Inspector(m_panelScene);
    m_SceneInspector->Set(DirectZob::GetInstance()->GetLightManager()->GetVariablesExposer());

    auto* editMenu = new wxMenu();
    m_undoItem = editMenu->Append(wxID_UNDO, _("Undo"));
    m_redoItem = editMenu->Append(wxID_REDO, _("Redo"));
    m_menubar1->Insert(1, editMenu, _("Edit"));
    Bind(wxEVT_MENU, &MainWindowInterface::OnUndo, this, wxID_UNDO);
    Bind(wxEVT_MENU, &MainWindowInterface::OnRedo, this, wxID_REDO);
    m_renderPanel->Bind(wxEVT_MOUSE_CAPTURE_LOST, &MainWindowInterface::OnMouseCaptureLost, this);
    UpdateHistoryMenu();

    int l = ZobComponentFactory::eComponentType::__eComponent_MAX__;
    for (int i = 0; i < l; i++)
    {
        wxMenuItem* mi = new wxMenuItem(m_gizmosMenu, wxID_ANY, wxGetTranslation(ZobComponentFactory::eComponentTypeStr[i]), wxEmptyString, wxITEM_CHECK);
        m_treeMenuAddComponent->Append(mi);
        m_treeMenuAddComponent->Bind(wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(MainWindowInterface::OnAddComponent), this, mi->GetId());
    }
    
    m_directZob->GetZobObjectManager()->RegisterOnRemoveObjectCallback(MainWindowInterface::OnRemoveZobObject);

#if WINDOWS
    m_renderPanel->SetDoubleBuffered(true);
#endif
    m_timer.SetOwner(this);
    this->Bind(wxEVT_TIMER, &MainWindowInterface::OnTimer, this);
    Connect(wxID_ANY, wxEVT_IDLE, wxIdleEventHandler(MainWindowInterface::OnIdle));
    m_renderPanel->Bind(wxEVT_PAINT, &MainWindowInterface::OnPaint, this);
    wxDisplay display(wxDisplay::GetFromWindow(this));
    wxRect screen = display.GetGeometry();
    this->SetSize(50, 50, screen.width-100, screen.height-100);
    m_renderPanel->GetClientSize(&m_renderWidth, &m_renderHeight);
    m_renderThread = std::thread(&MainWindowInterface::MyThread, this);
    m_timer.Start(16);
}
void MainWindowInterface::OnRemoveZobObject(ZobObject* z)
{
    if (!m_singleton->m_history.IsRemovingRecordedObject(z->GetIdValue()))
        m_singleton->OnUnrecordedChange();
    m_singleton->m_editor->OnRemovingObject(z);
    m_singleton->m_treeRefreshPending = true;
}
void MainWindowInterface::MyThread()
{
    for (;;)
    {
        int width;
        int height;
        {
            std::unique_lock<std::mutex> lock(m_frameMutex);
            m_frameCondition.wait(lock, [this] {
                return !m_run || (!m_renderedAFrame && !m_sceneLoadedPending &&
                    m_renderWidth > 0 && m_renderHeight > 0);
            });
            if (!m_run)
                return;
            width = m_renderWidth;
            height = m_renderHeight;
        }
        std::lock_guard<std::recursive_mutex> engineLock(m_engineMutex);
        if (m_sceneLoadedPending)
            continue;
        m_editor->UpdateEngine();
        m_directZob->Resize(width, height);
        RenderAFrame();
        m_editor->PostUpdate();
        width = m_directZob->GetBufferWidth();
        height = m_directZob->GetBufferHeight();
        const uint* pixels = m_directZob->GetEditorBufferDataNoConst();
        {
            std::lock_guard<std::mutex> lock(m_frameMutex);
            m_frameWidth = width;
            m_frameHeight = height;
            m_framePixels.assign(pixels, pixels + static_cast<size_t>(width) * height);
            m_renderedAFrame = true;
        }
    }
}

void MainWindowInterface::RenderAFrame()
{
    if (m_directZob->GetEngine()->Started())
    {
        m_directZob->RunAFrame();
        m_directZob->EditorUpdate();
    }
}

void MainWindowInterface::OnAddComponent(wxCommandEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    int id = event.GetId();
    if (id)
    {
        wxMenu* mi = (wxMenu*)event.GetEventObject();
        std::string s = std::string(mi->GetLabel(id).c_str());
        ZobObject* selected = m_editor->GetSelectedObject();
        const size_t componentCount = selected ? selected->GetComponents()->size() : 0;
        m_editor->AddComponent(s);
        if (selected && selected->GetComponents()->size() != componentCount)
            OnUnrecordedChange();
        ZobObject* z = m_editor->GetSelectedObject();
        m_singleton->m_currentZobObjectInspector->Set(z);
    }
}

void MainWindowInterface::OnTimer(wxTimerEvent& event)
{
    int width, height;
    m_renderPanel->GetClientSize(&width, &height);
    {
        std::lock_guard<std::mutex> lock(m_frameMutex);
        m_renderWidth = width;
        m_renderHeight = height;
    }
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        bool sceneLoaded;
        {
            std::lock_guard<std::mutex> frameLock(m_frameMutex);
            sceneLoaded = m_sceneLoadedPending.exchange(false);
        }
        if (sceneLoaded)
            OnSceneLoaded();
        m_currentZobObjectInspector->ThreadSafeUpdate();
        if (m_treeRefreshPending.exchange(false))
            RefreshObjectTree();
        m_editor->UpdateInterface();
        UpdateHistoryMenu();
    }
    m_frameCondition.notify_one();
}

void MainWindowInterface::OnPaint(wxPaintEvent& event)
{
    std::vector<unsigned int> pixels;
    int width = 0;
    int height = 0;
    {
        std::lock_guard<std::mutex> lock(m_frameMutex);
        if (m_renderedAFrame)
        {
            pixels.swap(m_framePixels);
            width = m_frameWidth;
            height = m_frameHeight;
            m_renderedAFrame = false;
        }
    }
    if (!pixels.empty())
    {
        wxBitmap bitmap(width, height, 24);
        bool valid = false;
        {
            wxNativePixelData data(bitmap);
            if (data)
            {
                wxNativePixelData::Iterator p(data);
                size_t index = 0;
                for (int y = 0; y < height; ++y)
                {
                    wxNativePixelData::Iterator row = p;
                    for (int x = 0; x < width; ++x, ++p)
                    {
                        unsigned int color = pixels[index++];
                        p.Red() = (color >> 16) & 0xff;
                        p.Green() = (color >> 8) & 0xff;
                        p.Blue() = color & 0xff;
                    }
                    p = row;
                    p.OffsetY(data, 1);
                }
                valid = true;
            }
        }
        if (valid)
            m_bitmapBuffer = bitmap;
        else
            wxLogError("Cannot create the editor frame bitmap");
        m_frameCondition.notify_one();
    }
    DrawFrame();
}

void MainWindowInterface::OnIdle(wxIdleEvent& evt)
{
    bool frameReady;
    {
        std::lock_guard<std::mutex> lock(m_frameMutex);
        frameReady = m_renderedAFrame;
    }
    if (frameReady)
    {
        //m_editor->Update();
        m_renderPanel->Refresh();
        m_renderPanel->Update();
    }
}

void MainWindowInterface::DrawFrame()
{
#ifdef LINUX
    wxPaintDC  dc(m_renderPanel);
#elif WINDOWS
    wxBufferedPaintDC  dc(m_renderPanel);
#elif MACOS
    wxPaintDC  dc(m_renderPanel);
#endif
    if (m_bitmapBuffer.IsOk())
    {
        dc.DrawBitmap(m_bitmapBuffer, 0, 0);
    }
}

MainWindowInterface::~MainWindowInterface()
{
    m_timer.Stop();
    {
        std::lock_guard<std::mutex> lock(m_frameMutex);
        m_run = false;
    }
    m_frameCondition.notify_one();
    if (m_renderThread.joinable())
        m_renderThread.join();
    m_directZob->GetZobObjectManager()->RegisterOnRemoveObjectCallback(nullptr);
    delete m_EngineInspector;
    delete m_currentZobObjectInspector;
    delete m_SceneInspector;
    m_singleton = nullptr;
}

void MainWindowInterface::UnsetCurrentZobVariables(ZobObject* z)
{
    m_singleton->m_currentZobObjectInspector->Unset(z);
}

void MainWindowInterface::SetCurrentZobVariables(ZobObject* z)
{
    m_singleton->m_currentZobObjectInspector->Set(z);
    //m_singleton->m_notebookInspector->SetSelection(eInspectorTabs::eInpector_engine);
    m_singleton->m_notebookInspector->SetSelection(eInspectorTabs::eInpector_object);
    //m_singleton->m_notebookInspector->Refresh();
}

void MainWindowInterface::SetCurrentZobVariables(ZobVariablesExposer* zvars)
{
    m_singleton->m_currentZobObjectInspector->Set(zvars);
    m_singleton->m_notebookInspector->ChangeSelection(eInspectorTabs::eInpector_object);
    m_singleton->m_notebookInspector->Refresh();
}

void MainWindowInterface::OnNewScene()
{
    m_singleton->m_currentZobObjectInspector->Clear();
    //m_singleton->m_notebookInspector->ChangeSelection(eInspectorTabs::eInpector_engine);
    m_singleton->m_notebookInspector->ChangeSelection(eInspectorTabs::eInpector_object);
    m_singleton->m_notebookInspector->Refresh();
}

void MainWindowInterface::OnPlay(wxCommandEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    m_editor->FinishObjectMove();
    if (m_renderPanel->HasCapture())
        m_renderPanel->ReleaseMouse();
    if (!m_editor->OnPlay())
        return;
    m_Pause->SetValue(0);
    m_Stop->SetValue(0);
    m_Play->SetValue(1);
    //m_directZob->GetZobObjectManager()->Init(NULL);
    m_directZob->StartPhysic();
}

void MainWindowInterface::OnPause(wxCommandEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    m_Pause->SetValue(1);
    m_Stop->SetValue(0);
    m_Play->SetValue(0);
    m_directZob->StopPhysic(0);
}

void MainWindowInterface::OnInspectorUpdate(wxCommandEvent& event)
{
    
}

void MainWindowInterface::OnStop(wxCommandEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    m_Pause->SetValue(0);
    m_Stop->SetValue(1);
    m_Play->SetValue(0);
    m_directZob->StopPhysic(1);
    if (!m_editor->OnStop())
        DirectZob::LogError("Cannot restore the scene after simulation");
    //m_directZob->GetZobObjectManager()->Init(NULL);
}

void MainWindowInterface::OnMaximize(wxMaximizeEvent& event)
{
    //m_splitter3->SetSashSize(-250);
    //m_panelInspector->SetSize(250, -1);
    //wxSize toto = m_panelInspector->GetSize();
}

void MainWindowInterface::OnSceneLoaded()
{
    if (!wxIsMainThread())
    {
        std::lock_guard<std::mutex> lock(m_singleton->m_frameMutex);
        m_singleton->m_sceneLoadedPending = true;
        return;
    }
    m_singleton->m_editor->OnNewScene();
    m_singleton->RefreshObjectTree();
}

void MainWindowInterface::OnCameraSelected(wxCommandEvent& event) 
{ 
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    //RefreshCamerasList();
    std::string cam = std::string(m_singleton->m_cameraSelector->GetStringSelection().mb_str());
    DirectZob::GetInstance()->GetCameraManager()->SetNextCamera(cam);
}

void MainWindowInterface::RefreshCamerasList()
{
    m_singleton->m_cameraSelector->Clear();
    const std::vector<Camera*>* cameras = DirectZob::GetInstance()->GetCameraManager()->GetCameras();
    Camera* curCam = DirectZob::GetInstance()->GetCameraManager()->GetCurrentCamera();
    int i = 0;
    int j = 0;
    std::vector<Camera*>::const_iterator iter;
    for (iter = cameras->begin(); iter != cameras->end(); iter++)
    {
        m_singleton->m_cameraSelector->Append((*iter)->GetName());
        if (*iter == curCam)
        {
            j = i;
        }
        i++;
    }
    m_singleton->m_cameraSelector->SetSelection(j);
}

void MainWindowInterface::OnTreeSelChanging(wxTreeEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    zobTreeItemData* data = static_cast<zobTreeItemData*>(m_treeNode->GetItemData(event.GetItem()));
    if (data)
    {
        zobId id = ZobEntity::ZobIdFromString(data->zobIdStr);
        ZobObject* z = ZobEntity::GetEntity<ZobObject>(id);
        if (!z || z->IsEditorObject())
        {
            event.Veto();
        }
    }
}

void MainWindowInterface::OnTreeSelChanged(wxTreeEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    zobTreeItemData* data = static_cast<zobTreeItemData*>(m_treeNode->GetItemData(event.GetItem()));
    if (data)
    {
        zobId id = ZobEntity::ZobIdFromString(data->zobIdStr);
        ZobObject* z = ZobEntity::GetEntity<ZobObject>(id);
        if (z)
        {
            DirectZob::LogInfo("Selected %s", z->GetName().c_str());
            m_editor->SetSelectedObject(z);
            RefreshObjectTree();
        }
    }
}

void MainWindowInterface::UpdateTreeView()
{
    m_singleton->RefreshObjectTree();
}

void MainWindowInterface::RefreshObjectTree()
{
    wxEventBlocker blocker(m_singleton->m_treeNode);
    ZobObject* root = DirectZob::GetInstance()->GetZobObjectManager()->GetRootObject();
    m_singleton->m_treeNode->DeleteAllItems();
    wxTreeItemId rootNode = m_singleton->m_treeNode->AddRoot(root->GetName());
    zobTreeItemData* data = new zobTreeItemData();
    data->zobIdStr = root->ZobIdToString();
    m_singleton->m_treeNode->SetItemData(rootNode, data);
    m_singleton->BuildObjectTree(root, rootNode);
    m_singleton->m_treeNode->ExpandAll();
    ZobObject* z = m_editor->GetSelectedObject();
    if (z)
    {
        std::string id = z->ZobIdToString();
        wxTreeItemId item = SelectZobObjectInTree(m_singleton->m_treeNode->GetRootItem(), id);
        if (item.IsOk())
        {
            wxEventBlocker blocker(m_singleton->m_treeNode);
            m_singleton->m_treeNode->Unselect();
            m_singleton->m_treeNode->SelectItem(item);
        }
    }
}

void MainWindowInterface::OnStartDrag(wxTreeEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    wxTreeItemId item = event.GetItem();
    if (item.IsOk())
    {
        zobTreeItemData* data = static_cast<zobTreeItemData*>(m_treeNode->GetItemData(item));
        m_dragSource = data ? data->zobIdStr : "";
        ZobObject* source = ZobEntity::GetEntity<ZobObject>(ZobEntity::ZobIdFromString(m_dragSource));
        if (source && source->GetParent() && !source->IsEditorObject())
        {
            event.Allow();
        }
        else
        {
            m_dragSource = "";
        }
    }
}

void MainWindowInterface::OnEndDrag(wxTreeEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    wxTreeItemId item = event.GetItem();
    if (item.IsOk())
    {
        zobTreeItemData* data = static_cast<zobTreeItemData*>(m_treeNode->GetItemData(item));
        std::string dragTo = data ? data->zobIdStr : "";
        if (!dragTo.empty() && !m_dragSource.empty())
        {
            ZobObject* source = ZobEntity::GetEntity<ZobObject>(ZobEntity::ZobIdFromString(m_dragSource));
            ZobObject* newParent = ZobEntity::GetEntity<ZobObject>(ZobEntity::ZobIdFromString(dragTo));
            if (source && source->GetParent() && newParent && !newParent->IsEditorObject())
            {
                auto* previousParent = source->GetParent();
                const auto before = !m_editor->IsSimulationSession()
                    ? m_history.CaptureParent(source->GetIdValue(), newParent->GetIdValue()) : std::nullopt;
                DirectZob::GetInstance()->GetZobObjectManager()->Reparent(source, newParent);
                const bool changed = source->GetParent() != previousParent;
                EndPropertyEdit(before, changed);
                if (changed)
                    DirectZob::LogInfo("Re-parented '%s' under '%s'", source->GetName().c_str(), newParent->GetName().c_str());
                RefreshObjectTree();
            }
        }
    }
    m_dragSource = "";
}

wxTreeItemId MainWindowInterface::SelectZobObjectInTree(wxTreeItemId root, std::string& zobIdStr)
{
    wxTreeItemId item = root;
    wxTreeItemId child;
    wxTreeItemIdValue cookie;
    while (item.IsOk())
    {
        zobTreeItemData* data = static_cast<zobTreeItemData*>(m_treeNode->GetItemData(item));
        if (data && data->zobIdStr == zobIdStr)
        {
            return item;
        }
        child = m_treeNode->GetFirstChild(item, cookie);
        if (child.IsOk()) child = SelectZobObjectInTree( child, zobIdStr);
        if (child.IsOk()) return child;
        item = m_treeNode->GetNextSibling(item);
    } // while(item.IsOk())
    return item;
}

void MainWindowInterface::BuildObjectTree(ZobObject* z, wxTreeItemId node)
{  
    for (std::vector<ZobObject*>::const_iterator iter = z->GetChildren()->begin(); iter != z->GetChildren()->end(); iter++ )
    {
        zobId id = (*iter)->GetIdValue();
        ZobEntity::ZobType zt  =ZobEntity::GetType(id);
        if (zt!= ZobEntity::type_editor || ZobEditorManager::sShowEditorObjects)
        {
            wxTreeItemId newNode = m_treeNode->AppendItem(node, (*iter)->GetName());
            if (zt == ZobEntity::type_editor)
            {
                m_singleton->m_treeNode->SetItemTextColour(newNode, wxColour(128, 128, 128, 255));
            }
            zobTreeItemData* data = new zobTreeItemData();
            data->zobIdStr = (*iter)->ZobIdToString();
            m_singleton->m_treeNode->SetItemData(newNode, data);
            BuildObjectTree(*iter, newNode);
        }
    }
 }
void MainWindowInterface::FlushLog()
{
    std::vector<Events::event>* ev = DirectZob::GetInstance()->GetEventManager()->GetEventsStruct();
    if (ev->size())
    {
        for (std::vector<Events::event>::const_iterator iter = ev->begin(); iter != ev->end(); iter++)
        {

            switch ((*iter).t)
            {
            case Events::LogError:
                m_singleton->m_log->BeginTextColour(wxColour(255, 0, 0));
                break;
            case Events::LogWarning:
                m_singleton->m_log->BeginTextColour(wxColour(128, 128, 0));
                break;
            default:
                m_singleton->m_log->BeginTextColour(wxColour(0, 0, 200));
                break;
            }
            m_singleton->m_log->WriteText((*iter).m);
            m_singleton->m_log->Newline();
        }
        DirectZob::GetInstance()->GetEventManager()->ClearEvents();
        m_singleton->m_log->ScrollIntoView(m_singleton->m_log->GetCaretPosition(), WXK_PAGEDOWN);
    }
}
void MainWindowInterface::AddLog(const Events::event &e)
{
    return;
    switch (e.t)
    {
    case Events::LogError:
        m_singleton->m_log->BeginTextColour(wxColour(255, 0, 0));
        break;
    case Events::LogWarning:
        m_singleton->m_log->BeginTextColour(wxColour(128, 128, 0));
        break;
    default:
        m_singleton->m_log->BeginTextColour(wxColour(0, 0, 200));
        break;
    } 
    m_singleton->m_log->WriteText(e.m);
    m_singleton->m_log->Newline();
    m_singleton->m_log->ScrollIntoView(m_singleton->m_log->GetCaretPosition(), WXK_PAGEDOWN);
    /*
    if (s.length() > 0)
    {
        m_singleton->m_log->AppendText(s);
        m_singleton->m_log->AppendText("\n");
    }
    */
}

void MainWindowInterface::UpdateControls()
{
    m_singleton->m_currentZobObjectInspector->UpdateControls();
    m_singleton->m_EngineInspector->UpdateControls();
    m_singleton->m_SceneInspector->UpdateControls();
}

std::optional<EditorHistory::Property> MainWindowInterface::BeginPropertyEdit(
    const ZobVariablesExposer::wrapperData& variable)
{
    if (m_editor->IsSimulationSession())
        return std::nullopt;
    if (variable.callback == &ZobObject::ReloadVariablesFromLocalData ||
        variable.callback == &ZobObject::ReloadVariablesFromWorldData)
        return m_history.CaptureTransform(variable.id);
    return m_history.Capture(variable);
}

std::optional<EditorHistory::Property> MainWindowInterface::BeginTransformEdit(zobId id)
{
    return m_editor->IsSimulationSession() ? std::nullopt : m_history.CaptureTransform(id);
}

void MainWindowInterface::EndPropertyEdit(const std::optional<EditorHistory::Property>& before, bool changed)
{
    if (m_editor->IsSimulationSession() || !changed)
        return;
    if (before)
        m_history.Record(*before);
    else
        OnUnrecordedChange();
}

void MainWindowInterface::RecordObjectCreation(zobId id)
{
    if (!m_editor->IsSimulationSession())
        m_history.RecordCreation(id);
}

void MainWindowInterface::OnUnrecordedChange()
{
    if (!m_editor->IsSimulationSession() && (m_history.CanUndo() || m_history.CanRedo()))
    {
        m_history.Clear();
        DirectZob::LogWarning("Undo history cleared after an unsupported edit");
    }
}

void MainWindowInterface::UpdateHistoryMenu()
{
    const bool enabled = !m_editor->IsSimulationSession() && !m_editor->IsMovingObject();
    m_undoItem->Enable(enabled && m_history.CanUndo());
    m_redoItem->Enable(enabled && m_history.CanRedo());
}

void MainWindowInterface::OnUndo(wxCommandEvent&)
{
    if (auto* input = dynamic_cast<wxTextEntry*>(wxWindow::FindFocus()); input && input->IsEditable())
        m_renderPanel->SetFocus();
    bool failed = false;
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        if (!m_editor->IsSimulationSession() && !m_editor->IsMovingObject() && m_history.CanUndo())
        {
            const zobId target = m_history.UndoRemovalTarget();
            const zobId restored = m_history.UndoRestorationTarget();
            auto* selected = m_editor->GetSelectedObject();
            const bool deselected = target && selected && selected->GetIdValue() == target;
            if (deselected)
                m_editor->SetSelectedObject(nullptr);
            failed = !m_history.Undo();
            if (failed && deselected)
                m_editor->SetSelectedObject(ZobEntity::GetEntity<ZobObject>(target));
            if (!failed)
            {
                if (restored)
                    m_editor->SetSelectedObject(ZobEntity::GetEntity<ZobObject>(restored));
                UpdateControls();
                RefreshObjectTree();
            }
        }
        UpdateHistoryMenu();
    }
    if (failed)
        wxMessageBox(_("Could not undo this edit. Check the engine output."), _("Undo failed"), wxOK | wxICON_ERROR, this);
}

void MainWindowInterface::OnRedo(wxCommandEvent&)
{
    if (auto* input = dynamic_cast<wxTextEntry*>(wxWindow::FindFocus()); input && input->IsEditable())
        m_renderPanel->SetFocus();
    bool failed = false;
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        if (!m_editor->IsSimulationSession() && !m_editor->IsMovingObject() && m_history.CanRedo())
        {
            const zobId target = m_history.RedoRemovalTarget();
            const zobId restored = m_history.RedoRestorationTarget();
            auto* selected = m_editor->GetSelectedObject();
            const bool deselected = target && selected && selected->GetIdValue() == target;
            if (deselected)
                m_editor->SetSelectedObject(nullptr);
            failed = !m_history.Redo();
            if (failed && deselected)
                m_editor->SetSelectedObject(ZobEntity::GetEntity<ZobObject>(target));
            if (!failed)
            {
                if (restored)
                    m_editor->SetSelectedObject(ZobEntity::GetEntity<ZobObject>(restored));
                UpdateControls();
                RefreshObjectTree();
            }
        }
        UpdateHistoryMenu();
    }
    if (failed)
        wxMessageBox(_("Could not redo this edit. Check the engine output."), _("Redo failed"), wxOK | wxICON_ERROR, this);
}

void MainWindowInterface::OnMouseClick(wxMouseEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    m_editor->OnMouseClick(event);
}

void MainWindowInterface::OnKeyDown(wxKeyEvent& event)
{
    const bool shortcut = event.ControlDown() || event.MetaDown();
    const int key = event.GetKeyCode();
    if (shortcut && !event.AltDown() && (key == 'Z' || key == 'Y'))
    {
        const bool redo = key == 'Y' || (key == 'Z' && event.ShiftDown());
        auto* inspectorInput = dynamic_cast<InspectorTextCtrl*>(wxWindow::FindFocus());
        auto* input = dynamic_cast<wxTextEntry*>(wxWindow::FindFocus());
        if (input && input->IsEditable() && (!inspectorInput || inspectorInput->UseNativeHistory(redo)))
        {
            event.Skip();
            return;
        }
        wxCommandEvent command;
        if (redo)
            OnRedo(command);
        else
            OnUndo(command);
        return;
    }
    bool handled = false;
    if (wxGetKeyState(WXK_CONTROL))
    {
        //Object additioon
        if(wxGetKeyState(WXK_SHIFT))
        {
            wxCommandEvent e;
            switch (event.GetKeyCode())
            {
            case 'M':
                OnMenuAddMesh(e);
                handled = true;
                break;
            case 'O':
                OnMenuAddObject(e);
                handled = true;
                break;
            case 'S':
                OnMenuAddSprite(e);
                handled = true;
                break;
            case 'A':
                OnMenuAddAsset(e);
                handled = true;
                break;
            case 'L':
                OnMenuAddLight(e);
                handled = true;
                break;
            case 'C':
                OnMenuAddCamera(e);
                handled = true;
                break;
            }
        }
    }
    else
    {
        switch (event.GetKeyCode())
        {
        case 'Z':
        {
            std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
            m_editor->ZoomToSelected();
            handled = true;
            break;
        }
        }
    }
    if (!handled)
    {
        event.Skip();
    }
}

void MainWindowInterface::OnModificatorClick(wxCommandEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    wxToggleButton* b = (wxToggleButton*)event.GetEventObject();
    std::string s = std::string(b->GetLabel().c_str());
    if (s == "WT")
    {
        m_WT->SetValue(true);
        m_WR->SetValue(false);
        m_LT->SetValue(false);
        m_LR->SetValue(false);
        m_editor->SetObjectModificator(ZobEditorManager::eGizmo_translate, ZobEditorManager::space_world);
    }
    else if (s == "LT")
    {
        m_WT->SetValue(false);
        m_WR->SetValue(false);
        m_LT->SetValue(true);
        m_LR->SetValue(false);
        m_editor->SetObjectModificator(ZobEditorManager::eGizmo_translate, ZobEditorManager::space_local);
    }
    else if (s == "WR")
    {
        m_WT->SetValue(false);
        m_WR->SetValue(true);
        m_LT->SetValue(false);
        m_LR->SetValue(false);
        m_editor->SetObjectModificator(ZobEditorManager::eGizmo_rotate, ZobEditorManager::space_world);
    }
    else if (s == "LR")
    {
        m_WT->SetValue(false);
        m_WR->SetValue(false);
        m_LT->SetValue(false);
        m_LR->SetValue(true);
        m_editor->SetObjectModificator(ZobEditorManager::eGizmo_rotate, ZobEditorManager::space_local);
    }
}

void MainWindowInterface::OnMouseWheel(wxMouseEvent& event)
{ 
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    if(event.m_wheelRotation != 0)
    {
        float f = (float)event.m_wheelDelta / 40.0f * event.m_wheelRotation / abs(event.m_wheelRotation);
        DirectZob::GetInstance()->GetCameraManager()->GetCurrentCamera()->Zoom(f);
    }
}

void MainWindowInterface::OnMouseDown(wxMouseEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    m_editor->OnMouseDown(event);
    if (event.LeftDown() && m_editor->IsMovingObject() && !m_renderPanel->HasCapture())
        m_renderPanel->CaptureMouse();
    //m_mouseDx = event.GetX();
    //m_mouseDy = event.GetY();
    //DirectZob::LogError("-> %f, %f", m_mouseDx, m_mouseDy);
}

void MainWindowInterface::OnMouseUp(wxMouseEvent& event)
{
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        m_editor->OnMouseUp(event);
        if (m_renderPanel->HasCapture())
            m_renderPanel->ReleaseMouse();
    }
    if(event.ButtonUp(wxMouseButton::wxMOUSE_BTN_RIGHT))
    {
        m_renderPanel->PopupMenu(m_treeMenu, wxDefaultPosition);
    }
}

void MainWindowInterface::OnMouseCaptureLost(wxMouseCaptureLostEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    m_editor->FinishObjectMove();
    event.Skip();
}

void MainWindowInterface::OnMotion(wxMouseEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    m_editor->SetLastMouseEvent(event);
    //RefreshObjectTree();
}

void MainWindowInterface::OnNew(wxCommandEvent& event) 
{ 
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    if (m_renderPanel->HasCapture())
        m_renderPanel->ReleaseMouse();
    m_history.Clear();
    {
        std::lock_guard<std::mutex> frameLock(m_frameMutex);
        m_sceneLoadedPending = false;
    }
    m_frameCondition.notify_one();
    m_editor->Unload();
    m_directZob->Unload();
//    m_singleton->m_log->Clear();
    m_directZob->NewScene("");
    //m_singleton->m_editor->OnNewScene();
    OnSceneLoaded();
}

void MainWindowInterface::OnOpen(wxCommandEvent& event) 
{ 
    wxFileDialog openFileDialog(this, _("DirectZob Scene"), "", "", "dzs files (*.dzs)|*.dzs", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (openFileDialog.ShowModal() == wxID_CANCEL)
    {
        return;
    }
    std::string p = std::string(openFileDialog.GetDirectory().mb_str());
    std::string f = std::string(openFileDialog.GetFilename().mb_str());
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    if (m_renderPanel->HasCapture())
        m_renderPanel->ReleaseMouse();
    m_history.Clear();
    {
        std::lock_guard<std::mutex> frameLock(m_frameMutex);
        m_sceneLoadedPending = false;
    }
    m_frameCondition.notify_one();
    m_editor->Unload();
    m_directZob->Unload();
    m_directZob->LoadScene(p, f, MainWindowInterface::OnSceneLoaded, NULL);
}

void MainWindowInterface::OnSaveAs(wxCommandEvent& event) 
{ 
    wxFileDialog openFileDialog(this, _("DirectZob Scene"), "", "", "dzs files (*.dzs)|*.dzs", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (openFileDialog.ShowModal() == wxID_CANCEL)
    {
        return;
    }
    std::string p = std::string(openFileDialog.GetDirectory().mb_str());
    std::string f = std::string(openFileDialog.GetFilename().mb_str());
    bool saved;
    bool copyRequired = false;
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        std::error_code error;
        const bool sameDirectory = std::filesystem::equivalent(SceneLoader::GetResourcePath(), p, error);
        if (!sameDirectory || error)
        {
            for (auto* entity : ZobEntity::GetAllEntities())
            {
                for (const auto& variable : *entity->GetVariablesExposer()->GetWrappedVariables())
                {
                    if (variable.bSave && variable.type == ZobVariablesExposer::eWrapperType_path &&
                        static_cast<ZobFilePath*>(variable.ptr)->IsDefined())
                    {
                        copyRequired = true;
                        break;
                    }
                }
                if (copyRequired)
                    break;
            }
        }
        saved = !copyRequired && m_directZob->SaveScene(p, f);
    }
    if (copyRequired)
        wxMessageBox(_("Saving this scene in another directory requires copying its resources, which is not yet available."),
            _("Save unavailable"), wxOK | wxICON_WARNING, this);
    else if (!saved)
        wxMessageBox(_("Could not save the scene. Check the destination and engine output."), _("Save failed"), wxOK | wxICON_ERROR, this);
}

void MainWindowInterface::OnSave(wxCommandEvent& event) 
{ 
    bool canFastSave;
    bool saved = false;
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        canFastSave = m_directZob->CanFastSave();
        if (canFastSave)
            saved = m_directZob->SaveScene();
    }
    if (!canFastSave)
        OnSaveAs(event);
    else if (!saved)
        wxMessageBox(_("Could not save the scene. Check the destination and engine output."), _("Save failed"), wxOK | wxICON_ERROR, this);
}

void MainWindowInterface::OnExit(wxCommandEvent& event) 
{ 
    Close();
}

void MainWindowInterface::OnGizmosGrid(wxCommandEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    bool b = DirectZob::GetInstance()->GetEngine()->ShowGrid();
    DirectZob::GetInstance()->GetEngine()->ShowGrid(!b);
    OnUnrecordedChange();
}
void MainWindowInterface::OnGizmosText(wxCommandEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    bool b = DirectZob::GetInstance()->GetEngine()->ShowText();
    DirectZob::GetInstance()->GetEngine()->ShowText(!b);
    OnUnrecordedChange();
}
void MainWindowInterface::OnGizmosPhysics(wxCommandEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    bool b = DirectZob::GetInstance()->GetEngine()->DrawPhysyicsGizmos();
    DirectZob::GetInstance()->GetEngine()->DrawPhysyicsGizmos(!b);
    OnUnrecordedChange();
}
void MainWindowInterface::OnGizmosObjects(wxCommandEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    bool b = DirectZob::GetInstance()->GetEngine()->DrawZobObjectGizmos();
    DirectZob::GetInstance()->GetEngine()->DrawZobObjectGizmos(!b);
    OnUnrecordedChange();
}

void MainWindowInterface::OnTreeRightClick(wxTreeEvent& event)
{
    wxTreeItemId t = event.GetItem();
    if (!t.IsOk())
        return;
    {
        std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
        auto* data = static_cast<zobTreeItemData*>(m_treeNode->GetItemData(t));
        if (!data)
            return;
        auto* object = ZobEntity::GetEntity<ZobObject>(ZobEntity::ZobIdFromString(data->zobIdStr));
        if (!object || !m_editor->SetSelectedObject(object))
            return;
        wxEventBlocker blocker(m_treeNode);
        m_treeNode->SelectItem(t);
    }
    m_treeNode->PopupMenu(m_treeMenu, wxDefaultPosition);
}
void MainWindowInterface::OnTreeMenuSaveAsAsset(wxCommandEvent& event)
{
    wxFileDialog openFileDialog(this, _("DirectZob Aset"), "", "", ZOB_ASSET_EXT, wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (openFileDialog.ShowModal() == wxID_CANCEL)
    {
        return;
    }
    std::string p = std::string(openFileDialog.GetDirectory().mb_str());
    std::string f = std::string(openFileDialog.GetFilename().mb_str());
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    m_editor->SaveAsAsset(p, f);
}
void MainWindowInterface::OnMenuAddObject(wxCommandEvent& event)
{   
    //m_newObjectDialog
    m_editor->AddObject();
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    RefreshObjectTree();
}
void MainWindowInterface::OnTreeMenuRemove(wxCommandEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    auto* objects = m_directZob->GetZobObjectManager();
    auto* selected = m_editor->GetSelectedObject();
    if (!selected || selected == objects->GetRootObject() || selected->IsEditorObject())
        return;
    m_editor->SetSelectedObject(nullptr);
    if (m_editor->IsSimulationSession() || !m_history.DeleteSimpleObject(selected->GetIdValue()))
    {
        objects->RemoveZobObject(selected);
        objects->DeleteMarkedObjects();
    }
    RefreshObjectTree();
}

void MainWindowInterface::OnTreeMenuZoom(wxCommandEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    m_editor->ZoomToSelected();
}
void MainWindowInterface::OnTreeMenuDuplicate(wxCommandEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    const size_t count = ZobEntity::GetAllEntities().size();
    auto* original = m_editor->GetSelectedObject();
    m_editor->Duplicate();
    const size_t newCount = ZobEntity::GetAllEntities().size();
    auto* duplicate = m_editor->GetSelectedObject();
    if (newCount != count && !m_editor->IsSimulationSession())
    {
        if (newCount == count + 1 && duplicate && duplicate != original)
            m_history.RecordCreation(duplicate->GetIdValue());
        else
        {
            DirectZob::LogWarning("Undo is unavailable for this duplication");
            OnUnrecordedChange();
        }
    }
    RefreshObjectTree();
}
void MainWindowInterface::OnTreeMenuShowHide(wxCommandEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    auto* selected = m_editor->GetSelectedObject();
    const bool visible = selected && selected->IsVisible();
    const auto before = selected && !m_editor->IsSimulationSession()
        ? m_history.CaptureVisibility(selected->GetIdValue()) : std::nullopt;
    m_editor->ShowHide();
    EndPropertyEdit(before, selected && selected->IsVisible() != visible);
}
void MainWindowInterface::OnMenuAddMesh(wxCommandEvent& event)
{
    wxFileDialog openFileDialog(this, _("Mesh"), "", "", ZOB_MESH_EXT, wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (openFileDialog.ShowModal() == wxID_CANCEL)
    {
        return;
    }
    std::string p = std::string(openFileDialog.GetDirectory().mb_str());
    std::string f = std::string(openFileDialog.GetFilename().mb_str());
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    const size_t count = ZobEntity::GetAllEntities().size();
    m_editor->LoadMesh(p, f);
    if (ZobEntity::GetAllEntities().size() != count)
        OnUnrecordedChange();
    RefreshObjectTree();
}
void MainWindowInterface::OnMenuAddSprite(wxCommandEvent& event)
{

}
void MainWindowInterface::OnMenuAddAsset(wxCommandEvent& event)
{
    wxFileDialog openFileDialog(this, _("DirectZob Aset"), "", "", ZOB_ASSET_EXT, wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (openFileDialog.ShowModal() == wxID_CANCEL)
    {
        return;
    }
    std::string p = std::string(openFileDialog.GetDirectory().mb_str());
    std::string f = std::string(openFileDialog.GetFilename().mb_str());
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    const size_t count = ZobEntity::GetAllEntities().size();
    m_editor->LoadAsset(p, f);
    if (ZobEntity::GetAllEntities().size() != count)
        OnUnrecordedChange();
    RefreshObjectTree();
}
void MainWindowInterface::OnMenuAddLight(wxCommandEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    const size_t count = ZobEntity::GetAllEntities().size();
    m_editor->CreateLight();
    if (ZobEntity::GetAllEntities().size() != count)
        OnUnrecordedChange();
    RefreshObjectTree();
}
void MainWindowInterface::OnMenuAddCamera(wxCommandEvent& event)
{
    std::lock_guard<std::recursive_mutex> lock(m_engineMutex);
    const size_t count = ZobEntity::GetAllEntities().size();
    m_editor->CreateCamera();
    if (ZobEntity::GetAllEntities().size() != count)
        OnUnrecordedChange();
    RefreshObjectTree();
}