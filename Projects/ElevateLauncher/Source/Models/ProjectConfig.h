#pragma once

#include "Reflection.h"

import Elevate;

namespace EL
{
	struct ProjectConfig
	{
		BEGIN_STRUCT(ProjectConfig);
		std::string Name = "";
		PROPERTY(Name);
		bool UsesWwise = false;
		PROPERTY(UsesWwise);
		END_STRUCT();
	};
}
