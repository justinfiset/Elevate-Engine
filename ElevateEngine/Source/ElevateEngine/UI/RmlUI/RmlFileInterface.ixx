module;

#include <RmlUi/Core/FileInterface.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <ios>

export module Elevate.UI.RmlUI.FileInterface;

import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Paths;

export namespace Elevate::UI
{
	/// Routes RmlUi file requests through Elevate's virtual path resolver
	/// (engine://, editor://, content:// or absolute paths).
	class RmlFileInterface final : public Rml::FileInterface
	{
	public:
		Rml::FileHandle Open(const Rml::String& path) override
		{
			const std::filesystem::path resolved = PathResolver::Resolve(path);
			auto* file = new std::ifstream(resolved, std::ios::binary);
			if (!file->is_open())
			{
				delete file;
				CoreLogger::Warn("[RmlUi] Could not open file: {}", path);
				return 0;
			}
			return reinterpret_cast<Rml::FileHandle>(file);
		}

		void Close(Rml::FileHandle file) override
		{
			delete reinterpret_cast<std::ifstream*>(file);
		}

		size_t Read(void* buffer, size_t size, Rml::FileHandle file) override
		{
			auto* stream = reinterpret_cast<std::ifstream*>(file);
			if (!stream || !buffer || size == 0)
			{
				return 0;
			}

			stream->read(static_cast<char*>(buffer), static_cast<std::streamsize>(size));
			return static_cast<size_t>(stream->gcount());
		}

		bool Seek(Rml::FileHandle file, long offset, int origin) override
		{
			auto* stream = reinterpret_cast<std::ifstream*>(file);
			if (!stream)
			{
				return false;
			}

			std::ios_base::seekdir direction = std::ios_base::beg;
			if (origin == SEEK_CUR)
			{
				direction = std::ios_base::cur;
			}
			else if (origin == SEEK_END)
			{
				direction = std::ios_base::end;
			}

			stream->clear();
			stream->seekg(offset, direction);
			return stream->good();
		}

		size_t Tell(Rml::FileHandle file) override
		{
			auto* stream = reinterpret_cast<std::ifstream*>(file);
			if (!stream)
			{
				return 0;
			}

			const std::streampos position = stream->tellg();
			return position == std::streampos(-1) ? 0 : static_cast<size_t>(position);
		}
	};
}
