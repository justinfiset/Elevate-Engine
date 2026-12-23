module;

export module Elevate.Renderer.RenderState;

export namespace Elevate
{
	enum class CullFace
	{
		None,
		Front,
		Back,
		FrontAndBack
	};

	enum class BlendModeType
	{
		Alpha,
		PremultipliedAlpha,
		Additive,
		None
	};

	enum class DepthFunction
	{
		Less,
		LessEqual,
		Equal,
		Always,
		Never,
		Greater,
		GreaterEqual
	};

	struct RenderState
	{
		CullFace CullMode = CullFace::Back;
		bool DepthWrite = true;
		bool DepthTest = true;
		DepthFunction DepthFunc = DepthFunction::Less;
		BlendModeType BlendMode = BlendModeType::None;

		bool PolygonOffset = false;
		float PolygonOffsetFactor = 0.0f;
		float PolygonOffsetUnits = 0.0f;
	};
}
