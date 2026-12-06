#include "SVGRasterizer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>

#define NANOSVG_IMPLEMENTATION
#include "nanosvg/src/nanosvg.h"

#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvg/src/nanosvgrast.h"

namespace
{
	// UI icons are commonly authored on a 24px grid but drawn at 16px logical
	// pixels. Rendering them at 32px gives a clean 2x supersample (and matches
	// the 32px PNG icons they replace) instead of relying on mipmaps, which
	// ImGui's OpenGL3 backend overrides with its own GL_LINEAR sampler.
	constexpr int kMinSvgDimension = 32;
}

namespace Elevate
{
	bool RasterizeSVG(const char* path, int maxDimension, RasterizedImage& image)
	{
		image = {};

		if (path == nullptr)
		{
			return false;
		}

		NSVGimage* svg = nsvgParseFromFile(path, "px", 96.0f);
		if (svg == nullptr)
		{
			return false;
		}

		if (svg->width <= 0.0f || svg->height <= 0.0f)
		{
			nsvgDelete(svg);
			return false;
		}

		const float nativeSize = std::max(svg->width, svg->height);
		const int targetSize = maxDimension > 0 ? maxDimension : std::max(kMinSvgDimension, static_cast<int>(std::lround(nativeSize)));
		const float scale = static_cast<float>(targetSize) / nativeSize;
		const int width = std::max(1, static_cast<int>(std::lround(svg->width * scale)));
		const int height = std::max(1, static_cast<int>(std::lround(svg->height * scale)));

		unsigned char* pixels = static_cast<unsigned char*>(std::malloc(static_cast<std::size_t>(width) * height * 4));
		if (pixels == nullptr)
		{
			nsvgDelete(svg);
			return false;
		}

		NSVGrasterizer* rasterizer = nsvgCreateRasterizer();
		if (rasterizer == nullptr)
		{
			std::free(pixels);
			nsvgDelete(svg);
			return false;
		}

		nsvgRasterize(rasterizer, svg, 0.0f, 0.0f, scale, pixels, width, height, width * 4);

		nsvgDeleteRasterizer(rasterizer);
		nsvgDelete(svg);

		image.Pixels = pixels;
		image.Width = width;
		image.Height = height;
		image.Channels = 4;
		return true;
	}

	void FreeRasterizedImage(RasterizedImage& image)
	{
		std::free(image.Pixels);
		image = {};
	}
}
