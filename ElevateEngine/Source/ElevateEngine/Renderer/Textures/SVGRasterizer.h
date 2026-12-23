#pragma once

namespace Elevate
{
	struct RasterizedImage
	{
		unsigned char* Pixels = nullptr;
		int Width = 0;
		int Height = 0;
		int Channels = 0;
	};

	// Rasterizes an SVG file into non-premultiplied RGBA8 pixels.
	// maxDimension > 0 scales the longest edge to that pixel size.
	// maxDimension <= 0 uses the SVG's native size, but never less than 32px
	// so small icon SVGs stay crisp when drawn at 16px.
	// Pixels are allocated with malloc and must be released with
	// FreeRasterizedImage (or free).
	bool RasterizeSVG(const char* path, int maxDimension, RasterizedImage& image);

	void FreeRasterizedImage(RasterizedImage& image);
}
