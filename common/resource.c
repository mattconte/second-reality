#include <stdio.h>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"
#include "resource.h"

unsigned char *load_image(char *name, int *width, int *height)
{
	int channels;
	unsigned char *image = stbi_load(name, width, height, &channels, 3);

	if (image == NULL)
		fprintf(stderr, "error: can't load %s: %s\n", name,
						stbi_failure_reason());
	return image;
}

void free_image(unsigned char *image)
{
	stbi_image_free(image);
}
