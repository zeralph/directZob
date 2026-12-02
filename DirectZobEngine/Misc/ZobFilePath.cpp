#include "ZobFilePath.h"
#include "../DirectZob.h"
#include "../SceneLoader.h"
#include <filesystem>
#include <iostream>

namespace
{
std::string ArchivePath(const std::string& path, const std::string& file)
{
	std::string combined = path + file;
	std::replace(combined.begin(), combined.end(), '\\', '/');
	const auto first = combined.find_first_not_of('/');
	if (first == std::string::npos)
	{
		DirectZob::LogError("Empty archive resource path");
		return "";
	}
	std::filesystem::path normalized = std::filesystem::path(combined.substr(first)).lexically_normal();
	if (normalized.has_root_name() || normalized.has_root_directory())
	{
		DirectZob::LogError("Invalid archive resource path: %s", combined.c_str());
		return "";
	}
	for (const auto& part : normalized)
	{
		if (part == "..")
		{
			DirectZob::LogError("Archive resource path escapes its root: %s", combined.c_str());
			return "";
		}
	}
	return normalized.generic_string();
}
}

ZobFilePath::ZobFilePath()
{
	m_fileType = eFileType_any;
	m_buf = NULL;
	m_bufLen = 0;
	m_freeBuffer = true;
	m_fullPath = "";
	Reset();
}

ZobFilePath::ZobFilePath(std::string name, std::string path, std::string file, bool bAbsolute)
{
	m_name = name;
	m_path = path;
	NormalizePath(m_path);
	m_file = file;
	m_buf = NULL;
	m_bufLen = 0;
	m_bAbsolute = bAbsolute;
	m_fullPath = "";
	if (m_path.length() && m_path[m_path.length()- 1] != '/')
	{
		m_path.append("/");
	}
	m_freeBuffer = true;
}

ZobFilePath::ZobFilePath(std::string name, char* buffer, long len)
{
	m_name = name;
	m_path = "/";
	m_file = name;
	m_buf = buffer;
	m_bufLen = len;
	m_fullPath = "";
	m_bAbsolute = false;
	m_freeBuffer = false;
}

ZobFilePath::~ZobFilePath()
{
	Reset();
}

bool ZobFilePath::IsDefined()
{
	return m_name.size() && m_path.size() && m_file.size();
}

void ZobFilePath::ChangePath(std::string& path, std::string& file, bool bAbsolute)
{
	Reset();
	m_path = path;
	NormalizePath(m_path);
	m_file = file;
	m_bAbsolute = bAbsolute;
}

bool ZobFilePath::IsValid()
{
	if (!SceneLoader::LoadFromArchive() && m_freeBuffer)
	{
		GetFullPath();
	}
	if (m_bufLen > 0 && m_buf != NULL)
	{
		return true;
	}
	if (SceneLoader::LoadFromArchive())
	{
		const std::string fp = ArchivePath(m_path, m_file);
		if (fp.empty())
		{
			return false;
		}
		return PHYSFS_exists(fp.c_str());
	}
	else
	{
		std::string f = GetFullPath();
		std::ifstream infile;
		infile.open(f, std::ios::in | std::ios::binary);
		return (infile.good());
	}
}

void ZobFilePath::Reset()
{
	UnloadData();
	m_name = "";
	m_path = ""; 
	m_file = "";
	m_fullPath = "";
	m_fullPathWorkspace.clear();
	m_bAbsolute = false;
}

std::string ZobFilePath::GetFullPath()
{
	const std::string& workspace = SceneLoader::GetResourcePath();
	if (!m_bAbsolute && !m_fullPath.empty() && m_fullPathWorkspace != workspace)
	{
		UnloadData();
		m_fullPath.clear();
	}
	if (m_fullPath.length() == 0)
	{
		if (m_bAbsolute)
		{
			m_fullPath = m_path + m_file;
		}
		else
		{
			m_fullPath = workspace;
			m_fullPathWorkspace = workspace;
			if (m_fullPath.length() && m_fullPath[m_fullPath.length() - 1] != '/')
			{
				m_fullPath.append("/");
			}
			m_fullPath.append(m_path);
			m_fullPath.append(m_file);
		}
	}
	return m_fullPath;

}

std::string ZobFilePath::GetFullPathWithoutFile()
{
	std::string s;
	if (m_bAbsolute)
	{
		s = m_path;
	}
	else
	{
		s = std::string(SceneLoader::GetResourcePath());
		s = "";
		s.append(m_path);
	}
	return s;
}

void ZobFilePath::NormalizePath(std::string& path)
{
	if (!path.empty())
	{
		std::replace(path.begin(), path.end(), '\\', '/');
		if (path.length() == 0 || path[path.length() - 1] != '/')
		{
			path.append(std::string("/"));
		}
	}
}

std::string ZobFilePath::Serialize()
{
	std::string s = m_name;
	std::string rsc = SceneLoader::GetResourcePath();
	std::size_t i = m_path.find(rsc);
	if (m_bAbsolute && i == 0)
	{
		m_bAbsolute = false;
		i = rsc.length();
		m_path = '/' + m_path.substr(i, m_path.length() - i - 1);
		/*if (m_path.length() == 0 || m_path[m_path.length() - 1] != '/')
		{
			m_path.append(std::string("/"));
		}*/
	}
	s = s.append(";").append(m_path).append(";").append(m_file).append(";").append(m_bAbsolute?"1":"0");
	return s;
}

void ZobFilePath::LoadData()
{
	if (!SceneLoader::LoadFromArchive() && m_freeBuffer)
	{
		GetFullPath();
	}
	if (m_buf != NULL)
	{
		return;
	}
	if (SceneLoader::LoadFromArchive())
	{
		const std::string fp = ArchivePath(m_path, m_file);
		if (fp.empty())
		{
			return;
		}
		if (PHYSFS_exists(fp.c_str()))
		{
			PHYSFS_file* m_phyFile = PHYSFS_openRead(fp.c_str());
			if (m_phyFile)
			{
				m_bufLen = PHYSFS_fileLength(m_phyFile);
				m_buf = (char*)malloc(sizeof(char) * (m_bufLen + 1));
				int length_read = PHYSFS_readBytes(m_phyFile, m_buf, PHYSFS_fileLength(m_phyFile));
				m_buf[m_bufLen] = '\0';
				PHYSFS_close(m_phyFile);
			}
			else
			{
				m_buf = (char*)malloc(sizeof(char) * (1));
				m_buf[0] = '\0';
				DirectZob::LogError("cannot load %s from archive", fp.c_str());
			}
		}
		else
		{
			m_buf = (char*)malloc(sizeof(char) * (1));
			m_buf[0] = '\0';
			DirectZob::LogError("cannot find %s in archive", fp.c_str());
		}
	}
	else
	{
		std::string f = GetFullPath();
		std::ifstream infile;
		infile.open(f, std::ios::in | std::ios::binary);
		if (infile.good())
		{
			infile.seekg(0, std::ios::end);
			std::streamsize size = infile.tellg();
			infile.seekg(0, std::ios::beg);
			m_buf = (char*)malloc(sizeof(char) * (size + 1));
			infile.read(m_buf, size);
			m_buf[size] = '\0';
			m_bufLen = size;
		}
		else
		{
			m_buf = (char*)malloc(sizeof(char) * (1));
			m_buf[0] = '\0';
		}
	}
}

void ZobFilePath::UnloadData()
{
	if (m_buf && m_freeBuffer)
	{
		free(m_buf);
		m_buf = NULL;
		m_bufLen = 0;
	}
}

void ZobFilePath::Unserialize(std::string s)
{
	std::size_t del1, del2, del3 = 0;
	del1 = s.find(';');
	if (del1 != std::string::npos)
	{
		UnloadData();
		m_buf = nullptr;
		m_bufLen = 0;
		m_freeBuffer = true;
		m_fullPath.clear();
		m_fullPathWorkspace.clear();
		m_name = s.substr(0, del1);
		del2 = s.find(';', del1 + 1);
		if (del1 != std::string::npos)
		{
			m_path = s.substr(del1 + 1, del2 - (del1 + 1));
			NormalizePath(m_path);
			del3 = s.find(';', del2 + 1);
			if (del1 != std::string::npos)
			{
				m_file = s.substr(del2 + 1, del3 - (del2 + 1));
				m_bAbsolute = s.substr(del3 + 1, s.size() - 1) == "1";
			}
		}
	}
}