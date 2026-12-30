#include "sprite/Fs.h"

#include "sprite/Common.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <new>
#include <system_error>

namespace uni2 {
namespace fs {

namespace {

std::filesystem::path toPath(const std::string& path)
{
	return std::filesystem::path(path);
}

std::string systemMessage(const std::error_code& ec)
{
	return ec.message();
}

} // namespace

bool readFile(const std::string& path, std::vector<uint8_t>& out, std::string* error)
{
	out.clear();
	const std::filesystem::path target = toPath(path);
	std::error_code typeError;
	if (std::filesystem::is_directory(target, typeError))
	{
		setError(error, "cannot read '" + path + "': path is a directory");
		return false;
	}
	std::ifstream file(target, std::ios::binary | std::ios::ate);
	if (!file)
	{
		setError(error, "cannot open '" + path + "' for reading");
		return false;
	}

	const std::streamoff size = file.tellg();
	if (size < 0)
	{
		setError(error, "cannot determine the size of '" + path + "'");
		return false;
	}

	if (static_cast<uint64_t>(size) > static_cast<uint64_t>(out.max_size()))
	{
		setError(error, "cannot read '" + path + "': file is too large");
		return false;
	}
	try
	{
		out.resize(static_cast<size_t>(size));
	}
	catch (const std::bad_alloc&)
	{
		out.clear();
		setError(error, "cannot read '" + path + "': not enough memory for " + std::to_string(size) + " bytes");
		return false;
	}
	if (size > 0)
	{
		file.seekg(0, std::ios::beg);
		if (!file.read(reinterpret_cast<char*>(out.data()), size))
		{
			out.clear();
			setError(error, "cannot read '" + path + "'");
			return false;
		}
	}

	return true;
}

bool writeFile(const std::string& path, const uint8_t* data, size_t size, std::string* error)
{
	const std::filesystem::path target = toPath(path);
	if (target.has_parent_path())
	{
		std::error_code ec;
		std::filesystem::create_directories(target.parent_path(), ec);
		if (ec)
		{
			setError(error, "cannot create the parent directory of '" + path + "': " + systemMessage(ec));
			return false;
		}
	}

	std::ofstream file(target, std::ios::binary | std::ios::trunc);
	if (!file)
	{
		setError(error, "cannot open '" + path + "' for writing");
		return false;
	}

	if (size > 0)
		file.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));

	file.flush();
	if (!file)
	{
		setError(error, "cannot write '" + path + "'");
		return false;
	}

	return true;
}

bool writeFile(const std::string& path, const std::vector<uint8_t>& data, std::string* error)
{
	return writeFile(path, data.data(), data.size(), error);
}

bool writeFile(const std::string& path, const std::string& text, std::string* error)
{
	return writeFile(path, reinterpret_cast<const uint8_t*>(text.data()), text.size(), error);
}

bool exists(const std::string& path)
{
	std::error_code ec;
	return std::filesystem::exists(toPath(path), ec);
}

bool isDirectory(const std::string& path)
{
	std::error_code ec;
	return std::filesystem::is_directory(toPath(path), ec);
}

bool createDirectories(const std::string& path, std::string* error)
{
	std::error_code ec;
	std::filesystem::create_directories(toPath(path), ec);
	if (ec && !std::filesystem::is_directory(toPath(path), ec))
	{
		setError(error, "cannot create directory '" + path + "': " + systemMessage(ec));
		return false;
	}

	return true;
}

bool removeFile(const std::string& path, std::string* error)
{
	std::error_code ec;
	const bool removed = std::filesystem::remove(toPath(path), ec);
	if (ec)
	{
		setError(error, "cannot remove '" + path + "': " + systemMessage(ec));
		return false;
	}

	return removed;
}

bool removeDirectoryRecursive(const std::string& path, std::string* error)
{
	std::error_code ec;
	const uintmax_t removed = std::filesystem::remove_all(toPath(path), ec);
	if (ec)
	{
		setError(error, "cannot remove directory '" + path + "': " + systemMessage(ec));
		return false;
	}
	return removed > 0 || !exists(path);
}

bool copyFile(const std::string& from, const std::string& to, std::string* error)
{
	std::error_code ec;
	const std::filesystem::path target = toPath(to);
	if (target.has_parent_path())
	{
		std::filesystem::create_directories(target.parent_path(), ec);
		if (ec)
		{
			setError(error, "cannot create the parent directory of '" + to + "': " + systemMessage(ec));
			return false;
		}
	}
	ec.clear();
	std::filesystem::copy_file(toPath(from), target, std::filesystem::copy_options::overwrite_existing, ec);
	if (ec)
	{
		setError(error, "cannot copy '" + from + "' to '" + to + "': " + systemMessage(ec));
		return false;
	}
	return true;
}

bool copyDirectory(const std::string& from, const std::string& to, std::string* error)
{
	std::error_code ec;
	std::filesystem::create_directories(toPath(to), ec);
	if (ec)
	{
		setError(error, "cannot create directory '" + to + "': " + systemMessage(ec));
		return false;
	}
	std::filesystem::recursive_directory_iterator it(toPath(from), ec);
	std::filesystem::recursive_directory_iterator end;
	if (ec)
	{
		setError(error, "cannot walk directory '" + from + "': " + systemMessage(ec));
		return false;
	}
	for (; it != end; it.increment(ec))
	{
		if (ec)
		{
			setError(error, "cannot walk directory '" + from + "': " + systemMessage(ec));
			return false;
		}
		const std::filesystem::path relative = std::filesystem::relative(it->path(), toPath(from), ec);
		if (ec)
		{
			setError(error, "cannot resolve '" + it->path().string() + "'");
			return false;
		}
		const std::filesystem::path target = toPath(to) / relative;
		if (it->is_directory())
		{
			std::filesystem::create_directories(target, ec);
			if (ec)
			{
				setError(error, "cannot create directory '" + target.string() + "': " + systemMessage(ec));
				return false;
			}
		}
		else if (it->is_regular_file())
		{
			std::filesystem::copy_file(it->path(), target, std::filesystem::copy_options::overwrite_existing, ec);
			if (ec)
			{
				setError(error, "cannot copy '" + it->path().string() + "': " + systemMessage(ec));
				return false;
			}
		}
	}
	return true;
}

uint64_t fileSize(const std::string& path)
{
	std::error_code ec;
	const uintmax_t size = std::filesystem::file_size(toPath(path), ec);
	return ec ? 0 : static_cast<uint64_t>(size);
}

std::string absolute(const std::string& path)
{
	std::error_code ec;
	const std::filesystem::path result = std::filesystem::absolute(toPath(path), ec);
	return ec ? path : result.lexically_normal().string();
}

std::string currentDirectory()
{
	std::error_code ec;
	const std::filesystem::path result = std::filesystem::current_path(ec);
	return ec ? std::string() : result.string();
}

bool listDirectory(const std::string& path, std::vector<std::string>& names, std::string* error)
{
	names.clear();
	std::error_code ec;
	std::filesystem::directory_iterator it(toPath(path), ec);
	if (ec)
	{
		setError(error, "cannot list '" + path + "': " + systemMessage(ec));
		return false;
	}

	for (const std::filesystem::directory_iterator end; it != end; it.increment(ec))
	{
		if (ec)
		{
			setError(error, "cannot list '" + path + "': " + systemMessage(ec));
			return false;
		}

		std::error_code entryEc;
		if (it->is_regular_file(entryEc))
			names.push_back(it->path().filename().string());
	}

	std::sort(names.begin(), names.end());
	return true;
}

bool listSubdirectories(const std::string& path, std::vector<std::string>& names, std::string* error)
{
	names.clear();
	std::error_code ec;
	std::filesystem::directory_iterator it(toPath(path), ec);
	if (ec)
	{
		setError(error, "cannot list '" + path + "': " + systemMessage(ec));
		return false;
	}

	for (const std::filesystem::directory_iterator end; it != end; it.increment(ec))
	{
		if (ec)
		{
			setError(error, "cannot list '" + path + "': " + systemMessage(ec));
			return false;
		}

		std::error_code entryEc;
		if (it->is_directory(entryEc))
			names.push_back(it->path().filename().string());
	}

	std::sort(names.begin(), names.end());
	return true;
}

std::string join(const std::string& left, const std::string& right)
{
	if (left.empty())
		return right;
	if (right.empty())
		return left;

	const char last = left.back();
	if (last == '/' || last == '\\')
		return left + right;

	return left + "/" + right;
}

std::string join(const std::string& a, const std::string& b, const std::string& c)
{
	return join(join(a, b), c);
}

std::string parent(const std::string& path)
{
	const size_t slash = path.find_last_of("/\\");
	return slash == std::string::npos ? std::string() : path.substr(0, slash);
}

std::string fileName(const std::string& path)
{
	const size_t slash = path.find_last_of("/\\");
	return slash == std::string::npos ? path : path.substr(slash + 1);
}

std::string stem(const std::string& path)
{
	const std::string name = fileName(path);
	const size_t dot = name.find_last_of('.');
	return dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
}

std::string extension(const std::string& path)
{
	const std::string name = fileName(path);
	const size_t dot = name.find_last_of('.');
	return dot == std::string::npos || dot == 0 ? std::string() : name.substr(dot);
}

std::string withBackslashes(const std::string& path)
{
	std::string out = path;
	std::replace(out.begin(), out.end(), '/', '\\');
	return out;
}

std::string withForwardSlashes(const std::string& path)
{
	std::string out = path;
	std::replace(out.begin(), out.end(), '\\', '/');
	return out;
}

std::string trimTrailingSeparators(const std::string& path)
{
	size_t end = path.size();
	while (end > 1 && (path[end - 1] == '/' || path[end - 1] == '\\'))
		--end;
	return path.substr(0, end);
}

} // namespace fs
} // namespace uni2
