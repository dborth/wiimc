/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiImage.h
 ***************************************************************************/

#pragma once

enum class IMAGE
{
    TEXTURE,
    COLOR,
    DATA
};

//!Display, manage, and manipulate images in the GUI
class GuiImage : public GuiElement
{
    public:
        //!Constructor
        GuiImage();
        //!\overload
        //!\param img Pointer to GuiImageData element
        GuiImage(GuiImageData * img);
        //!\overload
        //!Sets up a new image from the image data specified
        //!\param img
        //!\param w Image width
        //!\param h Image height
        GuiImage(u8 * img, int w, int h);
        //!\overload
        //!Creates an image filled with the specified color
        //!\param w Image width
        //!\param h Image height
        //!\param c Image color
        GuiImage(int w, int h, PixelColor c);
        //!Destructor
        ~GuiImage();

        //!Operator overload: new, delete, new[] and delete[]
        void *operator new(size_t size);
        void operator delete(void *p);
        void *operator new[](size_t size);
        void operator delete[](void *p);

        //!Sets the image rotation angle for drawing
        //!\param a Angle (in degrees)
        void setAngle(float a);
        //!Sets the number of times to draw the image horizontally
        //!\param t Number of times to draw the image
        void setTile(int t);
        //!Sets the number of times to draw the image vertically
        //!\param t Number of times to draw the image
        void setTileVertical(int t);
        //!Draws the image over a larger area: the ends keep their size and
        //!the middle stretches. One GuiImageData can serve several sizes
        //!\param w Width on screen
        //!\param h Height on screen
        //!\param ex Columns at the left and right that keep their size
        //!\param ey Rows at the top and bottom that keep their size
        void setStretch(int w, int h, int ex = 0, int ey = 0);
        //!Constantly called to draw the image
        void draw();
        //!Gets the image data
        //!\return pointer to image data
        u8 * getImage();
        //!Sets up a new image using the GuiImageData object specified
        //!\param img Pointer to GuiImageData object
        void setImage(GuiImageData * img);
        //!\overload
        //!\param img Pointer to image data
        //!\param w Width
        //!\param h Height
        void setImage(u8 * img, int w, int h);
        //!Gets the pixel color at the specified coordinates of the image
        //!\param x X coordinate
        //!\param y Y coordinate
        PixelColor getPixel(int x, int y);
        //!Sets the pixel color at the specified coordinates of the image
        //!\param x X coordinate
        //!\param y Y coordinate
        //!\param color Pixel color
        void setPixel(int x, int y, PixelColor color);
        //!Directly modifies the image data to create a color-striped effect
        //!Alters the RGB values by the specified amount
        //!\param s Amount to increment/decrement the RGB values in the image
        void colorStripe(int s);
        //!Sets a stripe effect on the image, overlaying alpha blended rectangles
        //!Does not alter the image data
        //!\param s Alpha amount to draw over the image
        void setStripe(int s);
    protected:
        IMAGE imgType; //!< Type of image data (IMAGE::TEXTURE, IMAGE::COLOR, IMAGE::DATA)
        u8 * image; //!< Poiner to image data. May be shared with GuiImageData data
        u8 format; //!< Texture format
        f32 imageangle; //!< Angle to draw the image
        int tile; //!< Number of times to draw (tile) the image horizontally
        int tileVertical; //!< Number of times to draw (tile) the image vertically
        int stripe; //!< Alpha value (0-255) to apply a stripe effect to the texture
        int texWidth; //!< Width of a stretched image's texture
        int texHeight; //!< Height of a stretched image's texture
        int edgeX; //!< Columns of a stretched image that keep their size (-1 = not stretched)
        int edgeY; //!< Rows of a stretched image that keep their size
        int turns; //!< Quarter turns clockwise to draw the image with
        bool mirror; //!< Whether the image is drawn mirrored
        u8 shade; //!< Brightness to draw the image with (255 = as stored)
};
