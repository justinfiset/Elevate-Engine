module;

#include <string>

export module Elevate.Serialization.ISerializer;

import Elevate.Foundations.Bytes;
import Elevate.Serialization.PropertyField;

export namespace Elevate
{
	class ISerializer
	{
	public:
		virtual ~ISerializer() = default;

		/**
		 * @brief Serializes properties into a binary buffer.
		 * @param fields The properties to convert.
		 * @param outBuffer The destination buffer for serialized data.
		 * @return True if serialization succeeded, false otherwise.
		 */
		virtual bool Serialize(const PropertySet& fields, ByteBuffer& outBuffer) const = 0;

		virtual bool Serialize(const PropertySet& fields, std::string& outString) const
		{
			ByteBuffer buffer;
			bool status = Serialize(fields, buffer);
			outString = ByteUtils::ToString(buffer);
			return status;
		}

		/**
		 * @brief Deserializes a binary buffer back into properties.
		 * @param data The source buffer containing raw data.
		 * @param outFields The property set to be populated.
		 * @return True if data was valid and successfully mapped, false if corrupted or incompatible.
		 */
		virtual bool Deserialize(const ByteBuffer& data, PropertySet& outFields) = 0;

		virtual bool Deserialize(std::string_view data, PropertySet& outFields)
		{
			return Deserialize(ByteUtils::FromString(std::string(data)), outFields);
		}
	};
}