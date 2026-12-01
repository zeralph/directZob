#include "CameraManager.h"
#include "../DirectZob.h"
#include <algorithm>

CameraManager::CameraManager()
{
	m_cameras.clear();
	m_curCam = NULL;
	m_nextCamera = NULL;
}

CameraManager::~CameraManager()
{
//	for (int i = 0; i < m_cameras.size(); i++)
//	{
//		delete (m_cameras[i]);
//	}
	m_cameras.clear();
}

void CameraManager::UnloadAll()
{
	m_curCam = NULL;
	m_nextCamera = NULL;
	m_cameras.clear();
}

void CameraManager::RemoveCamera(Camera* c)
{
	auto camera = std::find(m_cameras.begin(), m_cameras.end(), c);
	if (camera == m_cameras.end())
	{
		return;
	}
	const bool wasCurrent = c == m_curCam;
	if (wasCurrent)
	{
		c->SetActive(false);
		m_curCam = NULL;
	}
	if (c == m_nextCamera)
	{
		m_nextCamera = NULL;
	}
	*camera = m_cameras.back();
	m_cameras.pop_back();
	if (wasCurrent && !m_cameras.empty())
	{
		m_curCam = m_nextCamera ? m_nextCamera : m_cameras.front();
		m_nextCamera = NULL;
		m_curCam->SetActive(true);
	}
}

Camera* CameraManager::CreateEditorCamera()
{
	std::string s = std::string("EditorCamera");
	Camera* c = GetCamera(s);
	if (c)
	{
		SetNextCamera(s);
		return c;
	}
	else
	{
		std::string name = std::string("EditorCamera");
		c = DirectZob::GetInstance()->GetCameraManager()->CreateEditorCamera(name, Camera::eCamera_orbital_free, 45.0f, NULL);
		c->SetWorldPosition(-20,20,-20);
		ZobVector3 v = ZobVector3(0, 0, 0);
		c->SetTarget(&v);
		return c;
	}
}

void CameraManager::UpdateAfter()
{
	if (m_nextCamera)
	{
		if (m_curCam)
		{
			m_curCam->SetActive(false);
		}
		m_curCam = m_nextCamera;
		m_curCam->SetActive(true);
		m_nextCamera = NULL;
	}
}

Camera* CameraManager::CreateCamera(Camera::eCameraType type, ZobObject* parent)
{
	int l = m_cameras.size();
	std::string name = std::string("camera_").append(std::to_string((l)));
	switch(type)
	{
	case Camera::eCamera_base:
		name = std::string("Fixed_").append(name);
		break;
	case Camera::eCamera_follow:
		name = std::string("Follow_").append(name);
		break;
	case Camera::eCamera_fps:
		name = std::string("FPS_").append(name);
		break;
	case Camera::eCamera_orbital:
		name = std::string("Orbital_").append(name);
		break;
	default:
		name = std::string("UKN_").append(name);
		break;
	}
	Camera* c = DirectZob::GetInstance()->GetCameraManager()->CreateCamera(name, type, 45.0f, parent);
	c->SetWorldPosition(0, 5, 0);
	return c;
}

void CameraManager::SetNextCamera(const std::string& name)
{
	for (int i = 0; i < m_cameras.size(); i++)
	{
		if (m_cameras[i]->GetName() == name)
		{
			m_nextCamera = m_cameras[i];
			return;
		}
	}
}

void CameraManager::SwitchToNextAvailableCamera()
{
	if (m_cameras.empty())
	{
		DirectZob::LogWarning("Cannot switch camera: no cameras are available");
		return;
	}
	if (!m_curCam)
	{
		m_nextCamera = m_cameras.front();
		return;
	}
	int idx = 0;
	for (int i = 0; i < m_cameras.size(); i++)
	{
		if (m_cameras[i]->GetName() == m_curCam->GetName())
		{
			idx = i + 1;
			break;
		}
	}
	if(idx == m_cameras.size())
	{
		idx = 0;
	}
	m_nextCamera = m_cameras[idx];
}

void CameraManager::AddCamera(Camera* c)
{
	m_cameras.push_back(c);
	if (!m_curCam)
	{
		m_curCam = c;
		m_curCam->SetActive(true);
	}
}

Camera* CameraManager::CreateEditorCamera(std::string& name, Camera::eCameraType type, float fov, ZobObject* parent)
{
	if (GetCamera(name) == NULL)
	{
		Camera* c = new Camera(ZobEntity::ZobType::type_editor, name, type, fov, DirectZob::GetInstance()->GetEngine()->GetBufferData(), parent);
		AddCamera(c);
		return c;
	}
	else
	{
		return NULL;
	}
}

Camera* CameraManager::CreateCamera(std::string& name, Camera::eCameraType type, float fov, ZobObject* parent)
{
	if (GetCamera(name) == NULL)
	{
		Camera* c = new Camera(ZobEntity::ZobType::type_scene, name, type, fov, DirectZob::GetInstance()->GetEngine()->GetBufferData(), parent);
		AddCamera(c);
		return c;
	}
	else
	{
		return NULL;
	}
}

Camera* CameraManager::GetCamera(std::string& name) const
{
	for (std::vector<Camera*>::const_iterator iter = m_cameras.begin(); iter != m_cameras.end(); iter++)
	{
		if ((*iter)->GetName() == name)
		{
			return *iter;
		}
	}
	return NULL;
}

const std::vector<std::string> CameraManager::GetCameraList() const 
{
	std::vector<std::string> vec;
	vec.clear();
	for (std::vector<Camera*>::const_iterator iter = m_cameras.begin(); iter != m_cameras.end(); iter++)
	{
		vec.push_back((*iter)->GetName());
	}
	return vec;
}

const std::vector<Camera*>* CameraManager::GetCameras() const
{
	return &m_cameras;
}