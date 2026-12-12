export module Elevate.Editor.Settings;

// GCC 15 workaround for PR c++/124309: the primary interface must directly
// import modules also imported (directly or transitively) by its partitions,
// otherwise reading this BMI fails with "Bad import dependency".
// :UserSettings includes Reflection.h in its global module fragment, so the
// modules imported by that header must be listed here too.
import Elevate.Core.Objects.Category;
import Elevate.Core.Objects.Object;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Reflection.ReflectionTags;
import Elevate.Core.Types.TypeField;
import Elevate.Core.Types.TypeLayout;
import Elevate.Core.Types.TypeRegistry;
#ifdef EE_EDITOR_BUILD
import Elevate.Editor.Resources;
import Elevate.Editor.Types.EditorTypeTrait;
#endif
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Paths;
import Elevate.Foundations.Guid;
import Elevate.Foundations.Files;
import Elevate.Foundations.Bytes;
#ifdef EE_EDITOR_BUILD
import Elevate.Renderer.Texture;
#endif
import Elevate.Serialization.ISerializer;
import Elevate.Serialization.PropertyField;
import Elevate.Serialization.JsonSerializer;

export import :UserSettings;
export import :Store;
