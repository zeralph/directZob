#include "Inspector.h"
#include <wx/textctrl.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/statbox.h>
#include <wx/checkbox.h>
#include "MainWindowInterface.h"
#include <string>
#include "../DirectZobEngine/ZobObjects/ZobObject.h"
#include "../DirectZobEngine/Managers/ZobObjectManager.h"
#include "ZobEditorManager.h"
#include <cmath>

wxSize Inspector::sLabelSize = wxSize(140, 20);
wxSize Inspector::sFloatSize = wxSize(100, 20);
wxSize Inspector::sColorSize = wxSize(100, 20);
wxSize Inspector::sBoolSize = wxSize(250, 20);
wxSize Inspector::sStringSize = wxSize(100, 20);
wxSize Inspector::sComboSize = wxSize(100, 20);
wxSize Inspector::sCheckBoxSize = wxSize(100, 20);

bool Inspector::FloatToString(float f, std::string& s)
{
	s = to_string(f).c_str();
	s.erase(s.find_last_not_of('0') + 1, std::string::npos);
	s.erase(s.find_last_not_of('.') + 1, std::string::npos);
	return true;
}

bool Inspector::StringToFloat(const char* c, float& f)
{
	char* endptr;
	float result = strtof(c, &endptr);
	if (endptr == c || *endptr != '\0' || !std::isfinite(result)) {
		return false;
	}
	f = result;
	return true;
}

Inspector::Inspector(wxPanel* p)
{
	m_parentPanel = p;
	m_panel = NULL;
	m_currentObject = NULL;
	m_dirty = true;
	m_unset = false;
	//m_panel = p;
}

void Inspector::Reload()
{

}

void Inspector::Clear()
{
	m_dirty = true;
	for (auto* control : m_controls)
		control->Invalidate();
	m_controls.clear();
}

void Inspector::UpdateControls()
{
	if (m_dirty)
	{
		return;
	}
	for (std::vector<ZobControl*>::iterator iter = m_controls.begin(); iter != m_controls.end(); iter++)
	{
		ZobControl* zc = (*iter);
		if(zc->IsValid())
			zc->UpdateFromEngine();
	}
}
void Inspector::ThreadSafeUpdate()
{
	if (m_unset)
	{
		Set(static_cast<ZobObject*>(nullptr));
	}
}
void Inspector::Unset(ZobObject* z)
{
	if (m_currentObject == z)
	{
		Clear();
		m_unset = true;
	}
}
void Inspector::Set(ZobObject* z)
{
	m_currentObject = z;
	m_unset = false;
	if (!z)
	{
		Clear();
		delete m_panel;
		m_panel = nullptr;
		return;
	}
	m_dirty = true;
	if (m_panel)
	{
		Clear();
		delete m_panel;
	}
	m_panel = new wxPanel(m_parentPanel);
	m_panel->Hide();
	//Clear();
	std::vector<wxStaticBoxSizer*> sizers;
	wxStaticBoxSizer* boxSizer = new wxStaticBoxSizer(new wxStaticBox(m_panel, wxID_ANY, _("Entity")), wxVERTICAL);
	sizers.push_back(boxSizer);
	AddVars(z->GetVariablesExposer(), &sizers);
	std::vector<ZobComponent*>::const_iterator iter;
	for (iter = z->GetComponents()->begin(); iter != z->GetComponents()->end(); iter++)
	{
		const ZobComponent* zc = (*iter);
		if (ZobEntity::GetType(zc->GetIdValue()) != ZobEntity::type_editor || ZobEditorManager::sShowEditorObjects)
		{
			std::string compName = (*iter)->GetName();
			wxStaticBoxSizer* newSizer = new wxStaticBoxSizer(new wxStaticBox(m_panel, wxID_ANY, wxGetTranslation(compName.c_str())), wxVERTICAL);
			boxSizer->Add(newSizer, 0, wxALL, 1);
			sizers.push_back(newSizer);
			AddVars((*iter)->GetVariablesExposer(), &sizers);
		}
	}
	sizers.clear();
	m_panel->SetSizerAndFit(boxSizer, false);
	m_panel->Layout();
	//m_panel->Update();
	//m_panel->Refresh();
	m_panel->Show();
	m_parentPanel->SetVirtualSize(m_panel->GetSize());
	m_dirty = false;
}

void Inspector::Set(ZobVariablesExposer* vars)
{
	m_dirty = true;
	if (m_panel)
	{
		Clear();
		delete m_panel;
	}
	m_panel = new wxPanel(m_parentPanel);
	Clear();
	m_panel->Hide();
	std::vector<wxStaticBoxSizer*> sizers;
	wxStaticBoxSizer* boxSizer = new wxStaticBoxSizer(new wxStaticBox(m_panel, wxID_ANY, _("label")), wxVERTICAL);
	sizers.push_back(boxSizer);
	if (vars)
	{
		AddVars(vars, &sizers);
	}
	sizers.clear();
	m_panel->SetSizerAndFit(boxSizer, false);
	m_panel->Layout();
	m_panel->Show();
}

void Inspector::AddVars(ZobVariablesExposer* vars, std::vector<wxStaticBoxSizer*>* sizers)
{
	if (!vars)
	{
		return;
	}
	const std::vector<ZobVariablesExposer::wrapperData>* v = vars->GetWrappedVariables();
	for (std::vector<ZobVariablesExposer::wrapperData>::const_iterator iter = v->begin(); iter != v->end(); iter++)
	{
		const ZobVariablesExposer::wrapperData* w = &(*iter);
		if (w->bVisible)
		{
			if (w->type == ZobVariablesExposer::eWrapperType_path)
			{
				wxBoxSizer* b = sizers->back();
				ZobPathControl* f = new ZobPathControl(w, b, m_panel);
				m_controls.push_back(f);
			}
			else if (w->type == ZobVariablesExposer::eWrapperType_string)
			{
				wxBoxSizer* b = sizers->back();
				ZobStringCtrl* f = new ZobStringCtrl(w, b, m_panel);
				m_controls.push_back(f);
			}
			else if (w->type == ZobVariablesExposer::eWrapperType_ZobVector3)
			{
				wxBoxSizer* b = sizers->back();
				ZobVector3Ctrl* f = new ZobVector3Ctrl(w, b, m_panel);
				m_controls.push_back(f);
			}
			else if (w->type == ZobVariablesExposer::eWrapperType_float)
			{
				wxBoxSizer* b = sizers->back();
				ZobFloatCtrl* f = new ZobFloatCtrl(w, b, m_panel);
				m_controls.push_back(f);
			}
			else if (w->type == ZobVariablesExposer::eWrapperType_enum)
			{
				wxBoxSizer* b = sizers->back();
				ZobEnumCtrl* f = new ZobEnumCtrl(w, b, m_panel);
				m_controls.push_back(f);
			}
			else if (w->type == ZobVariablesExposer::eWrapperType_enumCombo)
			{
				//panel->Controls->Add(gcnew ZobControlEnumCombo(w));
			}
			else if (w->type == ZobVariablesExposer::eWrapperType_bool)
			{
				wxBoxSizer* b = sizers->back();
				ZobBoolCtrl* f = new ZobBoolCtrl(w, b, m_panel);
				m_controls.push_back(f);
			}
			else if (w->type == ZobVariablesExposer::eWrapperType_int ||
				w->type == ZobVariablesExposer::eWrapperType_uint)
			{
				wxBoxSizer* b = sizers->back();
				ZobIntegerCtrl* f = new ZobIntegerCtrl(w, b, m_panel);
				m_controls.push_back(f);
			}
			else if (w->type == ZobVariablesExposer::eWrapperType_startGroup)
			{
				wxStaticBoxSizer* newSizer = new wxStaticBoxSizer(new wxStaticBox(m_panel, wxID_ANY, wxGetTranslation(w->name.c_str())), wxVERTICAL);
				sizers->back()->Add(newSizer, 0, wxALL, 1);
				sizers->push_back(newSizer);
			}
			else if (w->type == ZobVariablesExposer::eWrapperType_endGroup)
			{
				assert((sizers->size() > 1));
				sizers->pop_back();
			}
			else if (w->type == ZobVariablesExposer::eWrapperType_zobId)
			{
				//panel->Controls->Add(gcnew ZobControlZobId(w));
				wxBoxSizer* b = sizers->back();
				ZobEntityControl* f = new ZobEntityControl(w, b, m_panel);
				m_controls.push_back(f);
			}
			else if (w->type == ZobVariablesExposer::eWrapperType_zobEntity)
			{
				wxBoxSizer* b = sizers->back();
				ZobReferenceControl* f = new ZobReferenceControl(w, b, m_panel);
				m_controls.push_back(f);
			}
			else if (w->type == ZobVariablesExposer::eWrapperType_zobColor)
			{
				wxBoxSizer* b = sizers->back();
				ZobColorControl* f = new ZobColorControl(w, b, m_panel);
				m_controls.push_back(f);
			}
			else if (w->type == ZobVariablesExposer::eWrapperType_action)
			{
				//panel->Controls->Add(gcnew ZobControlAction(w));
			}
			else
			{
				assert(NULL);
			}
		}
	}
	m_dirty = false;
}

Inspector::~Inspector()
{
	//Clear();
}

void Inspector::CreateStringControl(const ZobVariablesExposer::wrapperData* w, wxBoxSizer* b)
{

}

void Inspector::CreateBoolControl(const ZobVariablesExposer::wrapperData* w, wxBoxSizer* b)
{
}

void Inspector::CreateFloatControl(const ZobVariablesExposer::wrapperData* w, wxBoxSizer* b)
{

}

void Inspector::CreateZobVector3Control(const ZobVariablesExposer::wrapperData* w, wxBoxSizer* b)
{

}