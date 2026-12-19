#pragma once
#include <wx/rawbmp.h>
#include <wx/time.h>
#include <wx/timer.h>
#include <wx/graphics.h>
#include <wx/fileconf.h>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>
#include "MainWindow.h"
#include "EditorHistory.h"
#include "../DirectZobEngine/Events.h"

#define ZOB_ANY_EXT "all|*.*"
#define ZOB_ASSET_EXT "asset|*.dza"
#define ZOB_XML_EXT "xml|*.xml"
#define ZOB_SCENE_EXT "scene|*.dzs"
#define ZOB_MESH_EXT "mesh|*.gltf;*.obj;*.fbx"
#define ZOB_IMG_EXT "image|*.png;*.jpg;*.tga;*.jpeg"


class ZobObject;
class ZobEditorManager;
class DirectZob;
class Inspector;
class ZobVariablesExposer;
class zobTreeItemData : public wxTreeItemData
{
public:
//    zobTreeItemData();
//    ~zobTreeItemData();
public:
    std::string zobIdStr;
};
class MainWindowInterface : public MainWindow
{
public:
                                MainWindowInterface(DirectZob * dz, ZobEditorManager* dze);
                                ~MainWindowInterface() override;
    static MainWindowInterface* GetInstance() { return m_singleton; }
    std::recursive_mutex&       GetEngineMutex() { return m_engineMutex; }
    std::optional<EditorHistory::Property> BeginPropertyEdit(const ZobVariablesExposer::wrapperData& variable);
    std::optional<EditorHistory::Property> BeginTransformEdit(zobId id);
    void                        EndPropertyEdit(const std::optional<EditorHistory::Property>& before, bool changed);
    void                        RecordObjectCreation(zobId id);
    void                        OnUnrecordedChange();
    static void                 OnNewScene();
    static void                 FlushLog();
    static void                 AddLog(const Events::event& e);
    static void                 OnSceneLoaded();
    static void                 RefreshCamerasList();
    static void                 UpdateTreeView();
    static void                 SetCurrentZobVariables(ZobVariablesExposer* zvars);
    static void                 SetCurrentZobVariables(ZobObject* z);
    static void                 UnsetCurrentZobVariables(ZobObject* z);
    static void                 UpdateControls();
    static void                 OnInspectorUpdate(wxCommandEvent& event);
    static void                 OnRemoveZobObject(ZobObject* z);
    void                        OnModificatorClick(wxCommandEvent& event) override;
    void                        OnMouseWheel(wxMouseEvent& event) override;
    void                        OnMouseDown(wxMouseEvent& event) override;
    void                        OnMouseUp(wxMouseEvent& event) override;
    void                        OnMouseCaptureLost(wxMouseCaptureLostEvent& event);
    void                        OnMotion(wxMouseEvent& event) override;
    void                        OnMouseClick(wxMouseEvent& event) override;
    void                        OnNew(wxCommandEvent& event) override;
    void                        OnOpen(wxCommandEvent& event) override;
    void                        OnSaveAs(wxCommandEvent& event) override;
    void                        OnSave(wxCommandEvent& event) override;
    void                        OnExit(wxCommandEvent& event) override;
    void                        OnTreeSelChanged(wxTreeEvent& event) override;
    void                        OnCameraSelected(wxCommandEvent& event) override;
    void                        OnMaximize(wxMaximizeEvent& event) override;
    void                        OnPlay(wxCommandEvent& event) override;
    void                        OnPause(wxCommandEvent& event) override;
    void                        OnStop(wxCommandEvent& event) override;
    void                        OnStartDrag(wxTreeEvent& event) override ;
    void                        OnEndDrag(wxTreeEvent& event) override;
    void                        OnPaint(wxPaintEvent& event);
    void                        OnTimer(wxTimerEvent& event);
    void                        OnIdle(wxIdleEvent& evt);
    void                        OnGizmosGrid(wxCommandEvent& event) override;
    void                        OnGizmosText(wxCommandEvent& event) override;
    void                        OnGizmosPhysics(wxCommandEvent& event) override;
    void                        OnGizmosObjects(wxCommandEvent& event) override;
    void                        OnKeyDown(wxKeyEvent& event) override;
    
    //tree menu
    void OnMenuAddObject(wxCommandEvent& event) override;
    void OnTreeMenuRemove(wxCommandEvent& event) override;
    void OnTreeMenuSaveAsAsset(wxCommandEvent& event) override;
    void OnTreeMenuZoom(wxCommandEvent& event) override;
    void OnTreeMenuDuplicate(wxCommandEvent& event) override;
    void OnTreeMenuShowHide(wxCommandEvent& event) override;
    void OnTreeRightClick(wxTreeEvent& event) override;
    void OnMenuAddMesh(wxCommandEvent& event) override;
    void OnMenuAddSprite(wxCommandEvent& event) override;
    void OnMenuAddAsset(wxCommandEvent& event) override;
    void OnMenuAddLight(wxCommandEvent& event) override;
    void OnMenuAddCamera(wxCommandEvent& event) override;
    void OnAddComponent(wxCommandEvent& event);
    void OnTreeSelChanging(wxTreeEvent& event) override;
    void OnUndo(wxCommandEvent& event);
    void OnRedo(wxCommandEvent& event);

//private:
    
    DirectZob* m_directZob;
    ZobEditorManager* m_editor;

private:
    friend class EditorP0TestWindow;
    enum eInspectorTabs
    {
        eInpector_object = 0,
        eInpector_engine = 1,
    };
    void                        MyThread();
    wxTreeItemId                SelectZobObjectInTree(wxTreeItemId root, std::string& zobIdStr);
    void                        RefreshObjectTree();
    void                        RenderAFrame();
    void                        DrawFrame();
    void                        UpdateHistoryMenu();
    void                        BuildObjectTree(ZobObject* z, wxTreeItemId node);
    static                      MainWindowInterface* m_singleton;
    std::string                 m_dragSource;
 //   wxFont*                     m_logFont;
    Inspector*                  m_currentZobObjectInspector;
    Inspector*                  m_EngineInspector;
    Inspector*                  m_SceneInspector;
    wxMenu*                     m_componentsMenu;
    wxMenuItem*                 m_undoItem;
    wxMenuItem*                 m_redoItem;
    EditorHistory               m_history;
    wxBitmap                    m_bitmapBuffer;
    wxFileConfig                m_config;
    wxTimer                     m_timer;
    // Focus events may run synchronously while a UI operation holds this lock.
    std::recursive_mutex        m_engineMutex;
    std::mutex                  m_frameMutex;
    std::condition_variable     m_frameCondition;
    std::thread                 m_renderThread;
    bool                        m_run = true;
    bool                        m_renderedAFrame = false;
    std::atomic<bool>           m_sceneLoadedPending{false};
    std::atomic<bool>           m_treeRefreshPending{false};
    int                         m_renderWidth = 0;
    int                         m_renderHeight = 0;
    int                         m_frameWidth = 0;
    int                         m_frameHeight = 0;
    std::vector<unsigned int>   m_framePixels;
};