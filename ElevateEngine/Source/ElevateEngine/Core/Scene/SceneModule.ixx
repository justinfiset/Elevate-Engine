module;

export module Elevate.Core.Scene;

// GCC 15 workaround for PR c++/124309: the primary interface must directly
// import modules also imported (directly or transitively) by its partitions,
// otherwise reading this BMI fails with "Bad import dependency".
// This includes modules imported by headers that partitions include in their
// global module fragment (e.g. Reflection.h, which is included by GameObject,
// Scene and SceneType). Keep this list in sync when those headers gain imports.
import Elevate.Audio.Object;
import Elevate.Core.Events.Event;
import Elevate.Core.Objects.Category;
import Elevate.Core.Objects.Object;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Reflection.ReflectionTags;
import Elevate.Core.Transform.ITransformable;
import Elevate.Core.Types.ITypeTrait;
import Elevate.Core.Types.TypeField;
import Elevate.Core.Types.TypeLayout;
import Elevate.Core.Types.TypeRegistry;
#ifdef EE_EDITOR_BUILD
import Elevate.Editor.Resources;
import Elevate.Editor.Types.EditorTypeTrait;
#endif
import Elevate.Foundations.Assert;
import Elevate.Foundations.Bytes;
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Enums;
import Elevate.Foundations.Guid;
import Elevate.Foundations.Paths;
import Elevate.Foundations.Services;
import Elevate.Renderer.Texture;
import Elevate.Serialization.ISerializer;
import Elevate.Serialization.JsonSerializer;
import Elevate.Serialization.PropertyField;

export import :Fwd;

export import :Component;
export import :ComponentRegistry;
export import :ComponentTypeTrait;

export import :GameObject;

export import :Scene;
export import :SceneManager;
export import :SceneSerializer;
export import :SceneType;
