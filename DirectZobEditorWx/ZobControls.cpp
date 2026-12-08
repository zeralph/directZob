#include <wx/filedlg.h>
#include "ZobControls.h"
#include "Inspector.h"
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/sizer.h>
#include <wx/clrpicker.h>
#include <wx/combobox.h>
#include <wx/checkbox.h>
#include <wx/weakref.h>
#include <algorithm>
#include <charconv>
#include "MainWindowInterface.h"

/*------------------------------------------------
*
*	ZobControl
*
*/
ZobControl::ZobControl(const ZobVariablesExposer::wrapperData* w, wxBoxSizer* b, wxPanel* p) : wxPanel(p)
{
	m_vars = w;
	m_panel = p;
}
ZobControl::~ZobControl()
{
}
void ZobControl::UpdateFromEngine()
{
}
/*------------------------------------------------
*
*	ZobFloatCtrl
*
*/
ZobFloatCtrl::ZobFloatCtrl(const ZobVariablesExposer::wrapperData* w, wxBoxSizer* b, wxPanel* p) : ZobControl(w, b, p)
{
	wxBoxSizer* bs = new wxBoxSizer(wxHORIZONTAL);
	wxStaticText* t = new wxStaticText(p, wxID_ANY, wxGetTranslation(w->name.c_str()), wxDefaultPosition, Inspector::sLabelSize, 0);
	t->Wrap(-1);
	
	float* f = (float*)w->ptr;
	std::string s;
	Inspector::FloatToString(*f, s);
	m_f = new InspectorTextCtrl(p, s.c_str(), Inspector::sFloatSize,
		wxTE_PROCESS_ENTER | (w->bReadOnly ? wxTE_READONLY : 0));
	m_value = *f;
	bs->Add(m_f, 0, wxALL, 1);
	bs->Add(t, 0, wxALL, 1);
	b->Add(bs);
	m_f->Connect(wxEVT_KILL_FOCUS, wxFocusEventHandler(ZobFloatCtrl::OnInput), NULL, this);
	m_f->Bind(wxEVT_TEXT_ENTER, &ZobFloatCtrl::OnEnter, this);
}
void ZobFloatCtrl::OnInput(wxFocusEvent& event)
{
	Commit();
	event.Skip();
}
void ZobFloatCtrl::OnEnter(wxCommandEvent&)
{
	Commit();
}
void ZobFloatCtrl::Commit()
{
	std::lock_guard<std::recursive_mutex> lock(MainWindowInterface::GetInstance()->GetEngineMutex());
	if (!IsValid() || m_vars->bReadOnly)
		return;
	float f;
	const std::string value = m_f->GetValue().ToStdString();
	float* pf = static_cast<float*>(m_vars->ptr);
	const bool valid = Inspector::StringToFloat(value.c_str(), f);
	if (valid)
	{
		const bool changed = *pf != f;
		auto before = changed ? MainWindowInterface::GetInstance()->BeginPropertyEdit(*m_vars) : std::nullopt;
		*pf = f;
		if (changed && m_vars->callback)
		{
			m_vars->callback(m_vars->id);
		}
		MainWindowInterface::GetInstance()->EndPropertyEdit(before, changed);
	}
	else
	{
		DirectZob::LogWarning("Invalid float value '%s' for %s", value.c_str(), m_vars->name.c_str());
	}
	m_value = *pf;
	if (!valid || f != m_value)
	{
		std::string s;
		Inspector::FloatToString(m_value, s);
		m_f->ChangeValue(s);
	}
	m_f->MarkCommitted();
}
ZobFloatCtrl::~ZobFloatCtrl()
{

}
void ZobFloatCtrl::UpdateFromEngine()
{
	float f = *((float*)m_vars->ptr);
	if (m_value != f && !m_f->HasFocus())
	{
		std::string s;
		Inspector::FloatToString(f, s);
		wxEventBlocker blockerX(m_f);
		m_value = f;
		m_f->SetValue(s);
		m_f->MarkCommitted();
	}
}
ZobIntegerCtrl::ZobIntegerCtrl(const ZobVariablesExposer::wrapperData* w, wxBoxSizer* b, wxPanel* p) : ZobControl(w, b, p)
{
	wxBoxSizer* row = new wxBoxSizer(wxHORIZONTAL);
	m_t = new InspectorTextCtrl(p, "", Inspector::sFloatSize,
		wxTE_PROCESS_ENTER | (w->bReadOnly ? wxTE_READONLY : 0));
	wxStaticText* label = new wxStaticText(p, wxID_ANY, wxGetTranslation(w->name.c_str()), wxDefaultPosition, Inspector::sLabelSize);
	label->Wrap(-1);
	row->Add(m_t, 0, wxALL, 1);
	row->Add(label, 0, wxALL, 1);
	b->Add(row);
	UpdateFromEngine();
	m_t->Connect(wxEVT_KILL_FOCUS, wxFocusEventHandler(ZobIntegerCtrl::OnInput), NULL, this);
	m_t->Bind(wxEVT_TEXT_ENTER, &ZobIntegerCtrl::OnEnter, this);
}

void ZobIntegerCtrl::UpdateFromEngine()
{
	if (m_t->HasFocus())
		return;
	const std::string value = m_vars->type == ZobVariablesExposer::eWrapperType_int
		? std::to_string(*static_cast<int*>(m_vars->ptr))
		: std::to_string(*static_cast<uint*>(m_vars->ptr));
	if (m_t->GetValue().ToStdString() != value)
		m_t->ChangeValue(value);
	m_t->MarkCommitted();
}

void ZobIntegerCtrl::OnInput(wxFocusEvent& event)
{
	Commit();
	event.Skip();
}

void ZobIntegerCtrl::OnEnter(wxCommandEvent&)
{
	Commit();
}

void ZobIntegerCtrl::Commit()
{
	std::lock_guard<std::recursive_mutex> lock(MainWindowInterface::GetInstance()->GetEngineMutex());
	if (!IsValid())
		return;
	const std::string input = m_t->GetValue().ToStdString();
	bool valid = false;
	bool changed = false;
	std::optional<EditorHistory::Property> before;
	if (!m_vars->bReadOnly && m_vars->type == ZobVariablesExposer::eWrapperType_int)
	{
		int value;
		const auto result = std::from_chars(input.data(), input.data() + input.size(), value);
		valid = result.ec == std::errc() && result.ptr == input.data() + input.size();
		if (valid)
		{
			auto* target = static_cast<int*>(m_vars->ptr);
			changed = *target != value;
			if (changed)
				before = MainWindowInterface::GetInstance()->BeginPropertyEdit(*m_vars);
			*target = value;
		}
	}
	else if (!m_vars->bReadOnly)
	{
		uint value;
		const auto result = std::from_chars(input.data(), input.data() + input.size(), value);
		valid = result.ec == std::errc() && result.ptr == input.data() + input.size();
		if (valid)
		{
			auto* target = static_cast<uint*>(m_vars->ptr);
			changed = *target != value;
			if (changed)
				before = MainWindowInterface::GetInstance()->BeginPropertyEdit(*m_vars);
			*target = value;
		}
	}
	if (!valid && !m_vars->bReadOnly)
		DirectZob::LogWarning("Invalid integer value '%s' for %s", input.c_str(), m_vars->name.c_str());
	if (changed && m_vars->callback)
		m_vars->callback(m_vars->id);
	MainWindowInterface::GetInstance()->EndPropertyEdit(before, changed);
	const std::string value = m_vars->type == ZobVariablesExposer::eWrapperType_int
		? std::to_string(*static_cast<int*>(m_vars->ptr))
		: std::to_string(*static_cast<uint*>(m_vars->ptr));
	m_t->ChangeValue(value);
	m_t->MarkCommitted();
}
/*------------------------------------------------
*
*	ZobVector3Ctrl
*
*/
ZobVector3Ctrl::ZobVector3Ctrl(const ZobVariablesExposer::wrapperData* w, wxBoxSizer* b, wxPanel* p) : ZobControl(w, b, p)
{
	wxBoxSizer* bsv = new wxBoxSizer(wxVERTICAL);
	wxStaticText* t = new wxStaticText(p, wxID_ANY, wxGetTranslation(w->name.c_str()), wxDefaultPosition, Inspector::sLabelSize, 0);
	t->Wrap(-1);
	bsv->Add(t, 0, wxALL, 1);
	wxBoxSizer* bsh = new wxBoxSizer(wxHORIZONTAL);
	bsv->Add(bsh, 0, wxALL, 1);
	//wxStaticBoxSizer* bs = new wxStaticBoxSizer(new wxStaticBox(m_panel, wxID_ANY, _(w->name)), wxHORIZONTAL);
	ZobVector3* z = (ZobVector3*)w->ptr;
	//X
	m_x = z->x;
	std::string sx;
	Inspector::FloatToString(z->x, sx);
	m_tx = new InspectorTextCtrl(p, sx, Inspector::sFloatSize,
		wxTE_PROCESS_ENTER | (w->bReadOnly ? wxTE_READONLY : 0));
	bsh->Add(m_tx, 0, wxALL, 1);
	//Y
	m_y = z->y;
	std::string sy;
	Inspector::FloatToString(z->y, sy);
	m_ty = new InspectorTextCtrl(p, sy, Inspector::sFloatSize,
		wxTE_PROCESS_ENTER | (w->bReadOnly ? wxTE_READONLY : 0));
	bsh->Add(m_ty, 0, wxALL, 1);
	//Z
	m_z = z->z;
	std::string sz;
	Inspector::FloatToString(z->z, sz);
	m_tz = new InspectorTextCtrl(p, sz, Inspector::sFloatSize,
		wxTE_PROCESS_ENTER | (w->bReadOnly ? wxTE_READONLY : 0));
	bsh->Add(m_tz, 0, wxALL, 1);
	b->Add(bsv);
	//m_menu1->Bind(wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler( MainWindow::OnExit ), this, m_menuItem5->GetId());
	m_tx->Connect(wxEVT_KILL_FOCUS, wxFocusEventHandler(ZobVector3Ctrl::OnInputX), NULL, this);
	m_ty->Connect(wxEVT_KILL_FOCUS, wxFocusEventHandler(ZobVector3Ctrl::OnInputY), NULL, this);
	m_tz->Connect(wxEVT_KILL_FOCUS, wxFocusEventHandler(ZobVector3Ctrl::OnInputZ), NULL, this);
	m_tx->Bind(wxEVT_TEXT_ENTER, &ZobVector3Ctrl::OnEnterX, this);
	m_ty->Bind(wxEVT_TEXT_ENTER, &ZobVector3Ctrl::OnEnterY, this);
	m_tz->Bind(wxEVT_TEXT_ENTER, &ZobVector3Ctrl::OnEnterZ, this);
	//m_textCtrl18->Connect(wxEVT_CHAR, wxKeyEventHandler(MyFrame2::OnChar), NULL, this);
	//m_textCtrl18->Connect(wxEVT_CHAR, wxKeyEventHandler(MyFrame2::OnChar), NULL, this);
	//m_textCtrl18->Connect(wxEVT_CHAR, wxKeyEventHandler(MyFrame2::OnChar), NULL, this);
}
ZobVector3Ctrl::~ZobVector3Ctrl()
{

}
void ZobVector3Ctrl::UpdateFromEngine()
{
	ZobVector3* z = (ZobVector3*)m_vars->ptr;
	if (m_x != z->x && !m_tx->HasFocus())
	{
		wxEventBlocker blockerX(m_tx);
		m_x = z->x;
		std::string s;
		Inspector::FloatToString(z->x, s);
		m_tx->SetValue(s);
		m_tx->MarkCommitted();
	}
	if (m_y != z->y && !m_ty->HasFocus())
	{
		wxEventBlocker blockerY(m_ty);
		m_y = z->y;
		std::string s;
		Inspector::FloatToString(z->y, s);
		m_ty->SetValue(s);
		m_ty->MarkCommitted();
	}
	if (m_z != z->z && !m_tz->HasFocus())
	{
		wxEventBlocker blockerZ(m_tz);
		m_z = z->z;
		std::string s;
		Inspector::FloatToString(z->z, s);
		m_tz->SetValue(s);
		m_tz->MarkCommitted();
	}
}
void ZobVector3Ctrl::OnInputX(wxFocusEvent& event)
{
	Commit(m_tx, &ZobVector3::x, m_x);
	event.Skip();
}
void ZobVector3Ctrl::OnInputY(wxFocusEvent& event)
{
	Commit(m_ty, &ZobVector3::y, m_y);
	event.Skip();
}
void ZobVector3Ctrl::OnInputZ(wxFocusEvent& event)
{
	Commit(m_tz, &ZobVector3::z, m_z);
	event.Skip();
}
void ZobVector3Ctrl::OnEnterX(wxCommandEvent&)
{
	Commit(m_tx, &ZobVector3::x, m_x);
}
void ZobVector3Ctrl::OnEnterY(wxCommandEvent&)
{
	Commit(m_ty, &ZobVector3::y, m_y);
}
void ZobVector3Ctrl::OnEnterZ(wxCommandEvent&)
{
	Commit(m_tz, &ZobVector3::z, m_z);
}
void ZobVector3Ctrl::Commit(InspectorTextCtrl* text, float ZobVector3::* component, float& cached)
{
	std::lock_guard<std::recursive_mutex> lock(MainWindowInterface::GetInstance()->GetEngineMutex());
	if (!IsValid() || m_vars->bReadOnly)
		return;
	auto* vector = static_cast<ZobVector3*>(m_vars->ptr);
	const std::string input = text->GetValue().ToStdString();
	float value;
	const bool valid = Inspector::StringToFloat(input.c_str(), value);
	if (valid)
	{
		const bool changed = vector->*component != value;
		auto before = changed ? MainWindowInterface::GetInstance()->BeginPropertyEdit(*m_vars) : std::nullopt;
		vector->*component = value;
		if (changed && m_vars->callback)
			m_vars->callback(m_vars->id);
		MainWindowInterface::GetInstance()->EndPropertyEdit(before, changed);
	}
	else
	{
		DirectZob::LogWarning("Invalid float value '%s' for %s", input.c_str(), m_vars->name.c_str());
	}
	cached = vector->*component;
	if (!valid || value != cached)
	{
		std::string formatted;
		Inspector::FloatToString(cached, formatted);
		text->ChangeValue(formatted);
	}
	text->MarkCommitted();
}
/*------------------------------------------------
*
*	ZobEnumCtrl
*
*/
ZobEnumCtrl::ZobEnumCtrl(const ZobVariablesExposer::wrapperData* w, wxBoxSizer* b, wxPanel* p) : ZobControl(w, b, p)
{
	wxBoxSizer* bs = new wxBoxSizer(wxHORIZONTAL);
	wxStaticText* t = new wxStaticText(p, wxID_ANY, wxGetTranslation(w->name.c_str()), wxDefaultPosition, Inspector::sLabelSize, 0);
	t->Wrap(-1);
	
	m_c = new wxChoice(p, wxID_ANY, wxDefaultPosition, Inspector::sComboSize, 0, NULL, 0);

	std::vector<std::string>::const_iterator iter;
	for (iter = w->enumNames.begin(); iter != w->enumNames.end(); iter++)
	{
		m_c->Append((*iter));
	}
	const int value = *(int*)m_vars->ptr;
	const auto selected = std::find(w->enumValues.begin(), w->enumValues.end(), value);
	if (selected != w->enumValues.end())
		m_c->SetSelection(static_cast<int>(selected - w->enumValues.begin()));
	m_c->Enable(!w->bReadOnly);
	bs->Add(m_c, 0, wxALL, 1);
	bs->Add(t, 0, wxALL, 1);
	b->Add(bs);
	m_c->Connect(wxEVT_CHOICE, wxCommandEventHandler(ZobEnumCtrl::OnSelected), NULL, this);
}
ZobEnumCtrl::~ZobEnumCtrl()
{

}
void ZobEnumCtrl::UpdateFromEngine()
{
	const int value = *static_cast<int*>(m_vars->ptr);
	const auto selected = std::find(m_vars->enumValues.begin(), m_vars->enumValues.end(), value);
	const int index = selected == m_vars->enumValues.end()
		? wxNOT_FOUND : static_cast<int>(selected - m_vars->enumValues.begin());
	if (m_c->GetSelection() != index)
		m_c->SetSelection(index);
}
void ZobEnumCtrl::OnSelected(wxCommandEvent& event)
{ 
	std::lock_guard<std::recursive_mutex> lock(MainWindowInterface::GetInstance()->GetEngineMutex());
	if (!IsValid())
		return;
	int idx = m_c->GetSelection();
	if (m_vars->bReadOnly || idx == wxNOT_FOUND || static_cast<size_t>(idx) >= m_vars->enumValues.size())
		return;
	int enumValue = m_vars->enumValues.at(idx);
	int* v = (int*)m_vars->ptr;
	const bool changed = *v != enumValue;
	auto before = changed ? MainWindowInterface::GetInstance()->BeginPropertyEdit(*m_vars) : std::nullopt;
	*v = enumValue;
	if (m_vars->callback)
	{
		m_vars->callback(m_vars->id);
	}
	MainWindowInterface::GetInstance()->EndPropertyEdit(before, changed);
}
/*------------------------------------------------
*
*	ZobStringCtrl
*
*/
ZobStringCtrl::ZobStringCtrl(const ZobVariablesExposer::wrapperData* w, wxBoxSizer* b, wxPanel* p) : ZobControl(w, b, p)
{
	wxBoxSizer* bs = new wxBoxSizer(wxHORIZONTAL);
	wxStaticText* t = new wxStaticText(p, wxID_ANY, wxGetTranslation(w->name.c_str()), wxDefaultPosition, Inspector::sLabelSize, 0);
	t->Wrap(-1);
	
	std::string* s = (std::string*)w->ptr;
	m_value = std::string(s->c_str());
	m_t = new InspectorTextCtrl(p, s->c_str(), Inspector::sStringSize,
		wxTE_PROCESS_ENTER | (w->bReadOnly ? wxTE_READONLY : 0));
	bs->Add(m_t, 0, wxALL, 1);
	b->Add(bs);
	bs->Add(t, 0, wxALL, 1);
	m_t->Connect(wxEVT_KILL_FOCUS, wxFocusEventHandler(ZobStringCtrl::OnInput), NULL, this);
	m_t->Bind(wxEVT_TEXT_ENTER, &ZobStringCtrl::OnEnter, this);
}

ZobStringCtrl::~ZobStringCtrl()
{

}

void ZobStringCtrl::UpdateFromEngine()
{
	std::string* s = (std::string*)m_vars->ptr;
	std::string v = std::string(s->c_str());
	if (v != m_value && !m_t->HasFocus())
	{
		m_value = v;
		m_t->SetValue(v);
		m_t->MarkCommitted();
	}
}

void ZobStringCtrl::OnInput(wxFocusEvent& event)
{
	Commit();
	event.Skip();
}

void ZobStringCtrl::OnEnter(wxCommandEvent&)
{
	Commit();
}

void ZobStringCtrl::Commit()
{
	std::lock_guard<std::recursive_mutex> lock(MainWindowInterface::GetInstance()->GetEngineMutex());
	if (!IsValid() || m_vars->bReadOnly)
		return;
	std::string* s = (std::string*)m_vars->ptr;
	std::string n = m_t->GetValue().ToStdString();
	if (*s != n)
	{
		auto before = MainWindowInterface::GetInstance()->BeginPropertyEdit(*m_vars);
		s->assign(n);
		if (m_vars->callback)
			m_vars->callback(m_vars->id);
		MainWindowInterface::GetInstance()->EndPropertyEdit(before, true);
	}
	m_value = *s;
	m_t->ChangeValue(m_value);
	m_t->MarkCommitted();
}
/*------------------------------------------------
*
*	ZobBoolCtrl
*
*/
ZobBoolCtrl::ZobBoolCtrl(const ZobVariablesExposer::wrapperData* w, wxBoxSizer* b, wxPanel* p) : ZobControl(w, b, p)
{
	wxBoxSizer* bs = new wxBoxSizer(wxHORIZONTAL);
	bool* bval = (bool*)w->ptr;
	m_b = new wxCheckBox(p, wxID_ANY, _(""), wxDefaultPosition, Inspector::sCheckBoxSize, 0);
	wxStaticText* t = new wxStaticText(p, wxID_ANY, wxGetTranslation(w->name.c_str()), wxDefaultPosition, Inspector::sLabelSize, 0);
	t->Wrap(-1);
	bs->Add(m_b, 0, wxALL, 1);
	bs->Add(t, 0, wxALL, 1);
	b->Add(bs);
	m_b->Connect(wxEVT_CHECKBOX, wxCommandEventHandler(ZobBoolCtrl::OnUpdate), NULL, this);
	m_b->SetValue(*bval);
	m_b->Enable(!w->bReadOnly);
}

ZobBoolCtrl::~ZobBoolCtrl()
{

}

void ZobBoolCtrl::UpdateFromEngine()
{
	bool bval = *((bool*)m_vars->ptr);
	if (bval != m_b->GetValue())
	{
		m_b->SetValue(bval);
	}
}

void ZobBoolCtrl::OnUpdate(wxCommandEvent& event)
{
	std::lock_guard<std::recursive_mutex> lock(MainWindowInterface::GetInstance()->GetEngineMutex());
	if (!IsValid() || m_vars->bReadOnly)
		return;
	bool* pb = (bool*)m_vars->ptr;
	const bool changed = *pb != m_b->GetValue();
	auto before = changed ? MainWindowInterface::GetInstance()->BeginPropertyEdit(*m_vars) : std::nullopt;
	*pb = m_b->GetValue();
	if (m_vars->callback)
	{
		m_vars->callback(m_vars->id);
	}
	MainWindowInterface::GetInstance()->EndPropertyEdit(before, changed);
}

void ZobBoolCtrl::OnInput(wxFocusEvent& event)
{

}

/*------------------------------------------------
*
*	ZobColorCtrl
*
*/
ZobColorControl::ZobColorControl(const ZobVariablesExposer::wrapperData* w, wxBoxSizer* b, wxPanel* p) : ZobControl(w, b, p)
{
	wxBoxSizer* bs = new wxBoxSizer(wxHORIZONTAL);
	ZobColor* c = (ZobColor*)w->ptr;
	m_c = new wxColourPickerCtrl(p, wxID_ANY, *wxWHITE, wxDefaultPosition, Inspector::sColorSize);
	wxStaticText* t = new wxStaticText(p, wxID_ANY, wxGetTranslation(w->name.c_str()), wxDefaultPosition, Inspector::sLabelSize, 0);
	t->Wrap(-1);
	bs->Add(m_c, 0, wxALL, 1);
	bs->Add(t, 0, wxALL, 1);
	b->Add(bs);
	m_c->Connect(wxEVT_COLOURPICKER_CHANGED, wxCommandEventHandler(ZobColorControl::OnUpdate), NULL, this);
	wxColor wxc = wxColor();
	wxc.Set(c->GetRed(), c->GetGreen(), c->GetBlue(), c->GetAlpha());
	m_c->SetColour(wxc);
	m_c->Enable(!w->bReadOnly);
	//m_b->SetValue(*bval);
}
ZobColorControl::~ZobColorControl()
{
}
void ZobColorControl::UpdateFromEngine()
{
	ZobColor* c = (ZobColor*)m_vars->ptr;
	bool b = c->GetRed() != m_color.GetRed() || 
			c->GetGreen() != m_color.GetGreen() || 
			c->GetBlue() != m_color.GetBlue() || 
			c->GetAlpha() != m_color.GetAlpha();
	if(b)
	{
		m_color = c;
		wxColor wxc = wxColor();
		wxc.Set(c->GetRed(), c->GetGreen(), c->GetBlue(), c->GetAlpha());
		m_c->SetColour(wxc);
	}
}
void ZobColorControl::OnUpdate(wxCommandEvent& event)
{
	std::lock_guard<std::recursive_mutex> lock(MainWindowInterface::GetInstance()->GetEngineMutex());
	if (!IsValid() || m_vars->bReadOnly)
		return;
	wxColor wxc = m_c->GetColour();
	ZobColor* c = (ZobColor*)m_vars->ptr;
	const bool changed = c->GetAlpha() != wxc.GetAlpha() || c->GetRed() != wxc.GetRed() ||
		c->GetGreen() != wxc.GetGreen() || c->GetBlue() != wxc.GetBlue();
	auto before = changed ? MainWindowInterface::GetInstance()->BeginPropertyEdit(*m_vars) : std::nullopt;
	c->Set(wxc.GetAlpha(), wxc.GetRed(), wxc.GetGreen(), wxc.GetBlue());
	//*pb = m_c->GetValue();
	if (m_vars->callback)
	{
		m_vars->callback(m_vars->id);
	}
	MainWindowInterface::GetInstance()->EndPropertyEdit(before, changed);
}

/*------------------------------------------------
*
*	ZobEntityCtrl
*
*/
ZobEntityControl::ZobEntityControl(const ZobVariablesExposer::wrapperData* w, wxBoxSizer* b, wxPanel* p) : ZobControl(w, b, p)
{
	wxBoxSizer* bs = new wxBoxSizer(wxHORIZONTAL);
	m_t = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, Inspector::sStringSize, wxTE_READONLY);
	DirectZobType::zobId* zid = (DirectZobType::zobId*)w->ptr;
	std::stringstream ss;
	ss << *zid;
	m_t->SetValue(ss.str());
	wxStaticText* t = new wxStaticText(p, wxID_ANY, wxGetTranslation(w->name.c_str()), wxDefaultPosition, Inspector::sLabelSize, 0);
	bs->Add(m_t, 0, wxALL, 1);
	bs->Add(t, 0, wxALL, 1);
	b->Add(bs);
}
ZobEntityControl::~ZobEntityControl()
{
}
void ZobEntityControl::UpdateFromEngine()
{
}
void ZobEntityControl::OnUpdate(wxCommandEvent& event)
{
	std::lock_guard<std::recursive_mutex> lock(MainWindowInterface::GetInstance()->GetEngineMutex());
	if (IsValid() && m_vars->callback)
	{
		m_vars->callback(m_vars->id);
	}
}

ZobReferenceControl::ZobReferenceControl(const ZobVariablesExposer::wrapperData* w, wxBoxSizer* b, wxPanel* p) : ZobControl(w, b, p)
{
	wxBoxSizer* row = new wxBoxSizer(wxHORIZONTAL);
	m_choice = new wxChoice(p, wxID_ANY, wxDefaultPosition, Inspector::sComboSize);
	m_choice->Enable(!w->bReadOnly);
	auto* label = new wxStaticText(p, wxID_ANY, wxGetTranslation(w->name.c_str()), wxDefaultPosition, Inspector::sLabelSize);
	label->Wrap(-1);
	row->Add(m_choice, 0, wxALL, 1);
	row->Add(label, 0, wxALL, 1);
	b->Add(row);
	UpdateFromEngine();
	m_choice->Connect(wxEVT_CHOICE, wxCommandEventHandler(ZobReferenceControl::OnSelected), NULL, this);
}

void ZobReferenceControl::UpdateFromEngine()
{
	std::vector<zobId> ids{0};
	std::vector<std::string> labels{wxGetTranslation("None").ToStdString()};
	for (auto* entity : ZobEntity::GetAllEntities())
	{
		if (m_vars->acceptsEntity(entity))
		{
			ids.push_back(entity->GetIdValue());
			labels.push_back(entity->GetName() + " (" + entity->ZobIdToString() + ")");
		}
	}
	if (ids != m_ids || labels != m_labels)
	{
		m_ids = std::move(ids);
		m_labels = std::move(labels);
		m_choice->Clear();
		for (const auto& label : m_labels)
			m_choice->Append(wxString::FromUTF8(label.c_str()));
	}
	const auto* entity = m_vars->getEntity(m_vars->ptr);
	const zobId id = entity ? entity->GetIdValue() : 0;
	const auto selected = std::find(m_ids.begin(), m_ids.end(), id);
	m_choice->SetSelection(selected == m_ids.end() ? wxNOT_FOUND : static_cast<int>(selected - m_ids.begin()));
}

void ZobReferenceControl::OnSelected(wxCommandEvent& event)
{
	std::lock_guard<std::recursive_mutex> lock(MainWindowInterface::GetInstance()->GetEngineMutex());
	if (!IsValid())
		return;
	const int index = m_choice->GetSelection();
	if (m_vars->bReadOnly || index == wxNOT_FOUND || static_cast<size_t>(index) >= m_ids.size())
		return;
	const zobId id = m_ids[index];
	auto* entity = id ? ZobEntity::GetEntity<ZobEntity>(id) : nullptr;
	const auto* old = m_vars->getEntity(m_vars->ptr);
	const bool changed = (old ? old->GetIdValue() : 0) != id;
	auto before = changed ? MainWindowInterface::GetInstance()->BeginPropertyEdit(*m_vars) : std::nullopt;
	if ((id && !entity) || !m_vars->setEntity(m_vars->ptr, entity))
	{
		DirectZob::LogWarning("Cannot select entity %llu for %s", static_cast<unsigned long long>(id), m_vars->name.c_str());
		UpdateFromEngine();
		return;
	}
	if (m_vars->callback)
		m_vars->callback(m_vars->id);
	MainWindowInterface::GetInstance()->EndPropertyEdit(before, changed);
}

/*------------------------------------------------
*
*	ZobPathCtrl
*
*/
ZobPathControl::ZobPathControl(const ZobVariablesExposer::wrapperData* w, wxBoxSizer* b, wxPanel* p) : ZobControl(w, b, p)
{
	wxBoxSizer* bs = new wxBoxSizer(wxHORIZONTAL);
	auto* path = static_cast<ZobFilePath*>(w->ptr);
	m_t = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, Inspector::sStringSize, wxTE_READONLY);
	m_fullPath = path->GetFullPath();
	m_t->SetValue(m_fullPath);
	wxStaticText* t = new wxStaticText(p, wxID_ANY, wxGetTranslation(w->name.c_str()), wxDefaultPosition, Inspector::sLabelSize, 0);
	wxButton* btn = new wxButton(p, wxID_ANY, _("..."));
	btn->Enable(!w->bReadOnly);
	t->Wrap(-1);
	bs->Add(m_t, 0, wxALL, 1);
	bs->Add(btn, 0, wxALL, 1);
	bs->Add(t, 0, wxALL, 1);
	btn->Connect(wxEVT_COMMAND_BUTTON_CLICKED, wxCommandEventHandler(ZobPathControl::OnOpen), NULL, this);
	b->Add(bs);
}
void ZobPathControl::OnOpen(wxCommandEvent& event)
{
	const char* ft = ZOB_ANY_EXT;
	{
		std::lock_guard<std::recursive_mutex> lock(MainWindowInterface::GetInstance()->GetEngineMutex());
		if (!IsValid() || m_vars->bReadOnly)
			return;
		auto* zfp = static_cast<ZobFilePath*>(m_vars->ptr);
		switch (zfp->GetFileType())
		{
		case ZobFilePath::eFileType_asset:
			ft = ZOB_ASSET_EXT;
			break;
		case ZobFilePath::eFileType_image:
			ft = ZOB_IMG_EXT;
			break;
		case ZobFilePath::eFileType_mesh:
			ft = ZOB_MESH_EXT;
			break;
		case ZobFilePath::eFileType_scene:
			ft = ZOB_SCENE_EXT;
			break;
		case ZobFilePath::eFileType_xml:
			ft = ZOB_XML_EXT;
			break;
		default:
			break;
		}
	}
	wxWeakRef<ZobPathControl> control(this);
	wxFileDialog openFileDialog(this, _("DirectZob Scene"), "", "", ft, wxFD_OPEN | wxFD_FILE_MUST_EXIST);
	if (openFileDialog.ShowModal() == wxID_CANCEL)
	{
		return;
	}
	if (!control)
		return;
	std::lock_guard<std::recursive_mutex> lock(MainWindowInterface::GetInstance()->GetEngineMutex());
	if (!control->IsValid() || control->m_vars->bReadOnly)
		return;
	control->m_path = std::string(openFileDialog.GetDirectory().mb_str()) + '\\';
	control->m_file = std::string(openFileDialog.GetFilename().mb_str());
	control->m_fullPath = control->m_path + control->m_file;
	auto* zfp = static_cast<ZobFilePath*>(control->m_vars->ptr);
	const bool changed = zfp->GetPath() != control->m_path || zfp->GetFile() != control->m_file ||
		!zfp->IsAbsolute();
	zfp->ChangePath(control->m_path, control->m_file, true);
	if (control->m_vars->callback)
	{
		control->m_vars->callback(control->m_vars->id);
	}
	if (changed)
		MainWindowInterface::GetInstance()->OnUnrecordedChange();
}
ZobPathControl::~ZobPathControl()
{
}
void ZobPathControl::UpdateFromEngine()
{
	ZobFilePath* zfp = (ZobFilePath*)m_vars->ptr;
	if (zfp->GetFullPath() != m_fullPath)
	{
		m_fullPath = zfp->GetFullPath();
		m_t->SetValue(m_fullPath);
	}
}
void ZobPathControl::OnUpdate(wxCommandEvent& event)
{

}