/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiImageData.h
 ***************************************************************************/

#pragma once

//!Converts image data into a GX texture
class GuiImageData
{
    public:
        //!Constructor
        //!Converts PNG image data to IA8 if it has no colour in it and to
        //!RGBA8 otherwise
        //!\param i Image data
        GuiImageData(const u8 * i);
        //!\overload
        //!\param i Image data
        //!\param s Image data size
        //!\param f Target image format: GX_TF_RGB565 halves a JPEG's memory
        //!\param fw Width of the box the image is drawn fitted into, or 0
        //!\param fh Height of that box: a JPEG is unpacked no larger than it needs
        GuiImageData(const u8 * i, int s, u8 f = GX_TF_RGBA8, int fw = 0, int fh = 0);
        //!Destructor
        ~GuiImageData();

        //!Operator overload: new, delete, new[] and delete[]
        void *operator new(size_t size);
        void operator delete(void *p);
        void *operator new[](size_t size);
        void operator delete[](void *p);
        //!Sets the data pointer for the GuiImageData object
        //!\param i Image data pointer
        void setData(u8 * d);
        //!Sets the GuiImageData to a new image (assumes the same dimensions)
        //!\param i Image data
        //!\param s Image data size
        //!\param f Target image format
        void setImage(const u8 * i, int s = 0);
        //!Gets a pointer to the image data
        //!\return pointer to image data
        u8 * getImage();
        //!Draws a small image over a larger area: the ends keep their size
        //!and the middle stretches
        //!\param w Width on screen
        //!\param h Height on screen
        //!\param ex Columns at the left and right that keep their size
        //!\param ey Rows at the top and bottom that keep their size
        void setStretch(int w, int h, int ex = 0, int ey = 0);
        //!Draws the image mirrored left to right, turned, or both. The mirror
        //!comes first. Not for stretched images
        //!\param quarterTurns Quarter turns clockwise (0-3)
        //!\param mirrored Whether to mirror the image
        void setTurn(int quarterTurns, bool mirrored = false);
        //!Draws the image darker, such as a plain button from the image of
        //!the highlighted one
        //!\param s Brightness (0-255, 255 = as stored)
        void setShade(u8 s);
        //!Gets the image width on screen
        //!\return image width
        int getWidth();
        //!Gets the image height on screen
        //!\return image height
        int getHeight();
        //!Gets the width of the stored image
        //!\return texture width
        int getTextureWidth();
        //!Gets the height of the stored image
        //!\return texture height
        int getTextureHeight();
        //!Gets the columns at the left and right that keep their size
        //!\return columns, or -1 when the image is not stretched
        int getEdgeX();
        //!Gets the rows at the top and bottom that keep their size
        //!\return rows, or -1 when the image is not stretched
        int getEdgeY();
        //!Gets the quarter turns clockwise to draw the image with
        //!\return quarter turns (0-3)
        int getTurns();
        //!Gets whether the image is drawn mirrored
        //!\return true when mirrored
        bool getMirror();
        //!Gets the brightness to draw the image with
        //!\return brightness (0-255, 255 = as stored)
        u8 getShade();
        //!Gets the image texture format
        //!\return texture format
        u8 getFormat();
    protected:
        void loadPNG(const u8 *i); //!< Load a PNG
        //void LoadBMP(const u8 *i, int s); //!< Load a BMP
        void loadJPEG(const u8 *i, int s); //!< Load a JPEG
        //void LoadGIF(const u8 *i, int s); //!< Load a GIF
        u8 * data; //!< Image data
        u8 format; //!< Texture format
        bool greyAllowed; //!< An image with no colour in it may take a smaller format
        int fitW, fitH; //!< Box the image is drawn fitted into, or 0
        int height; //!< Height of image
        int width; //!< Width of image
        int stretchWidth; //!< Width on screen when stretched (0 = not stretched)
        int stretchHeight; //!< Height on screen when stretched
        int edgeX; //!< Columns at the left and right that keep their size
        int edgeY; //!< Rows at the top and bottom that keep their size
        int turns; //!< Quarter turns clockwise to draw the image with
        bool mirror; //!< Whether the image is drawn mirrored
        u8 shade; //!< Brightness to draw the image with (255 = as stored)
};
