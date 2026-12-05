export module Elevate.Editor.Settings;

// GCC 15 workaround for PR c++/124309: the primary interface must directly
// import modules also imported (directly or transitively) by its partitions,
// otherwise reading this BMI fails with "Bad import dependency".
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Paths;
import Elevate.Foundations.Guid;
import Elevate.Foundations.Files;
import Elevate.Foundations.Bytes;
import Elevate.Serialization.PropertyField;
import Elevate.Serialization.JsonSerializer;

export import :UserSettings;
export import :Store;
