// ==========================================================
// JPEG2000 J2K codestream Loader and Writer
//
// Design and implementation by
// - Hervé Drolon (drolon@infonie.fr)
//
// This file is part of FreeImage 3
//
// COVERED CODE IS PROVIDED UNDER THIS LICENSE ON AN "AS IS" BASIS, WITHOUT WARRANTY
// OF ANY KIND, EITHER EXPRESSED OR IMPLIED, INCLUDING, WITHOUT LIMITATION, WARRANTIES
// THAT THE COVERED CODE IS FREE OF DEFECTS, MERCHANTABLE, FIT FOR A PARTICULAR PURPOSE
// OR NON-INFRINGING. THE ENTIRE RISK AS TO THE QUALITY AND PERFORMANCE OF THE COVERED
// CODE IS WITH YOU. SHOULD ANY COVERED CODE PROVE DEFECTIVE IN ANY RESPECT, YOU (NOT
// THE INITIAL DEVELOPER OR ANY OTHER CONTRIBUTOR) ASSUME THE COST OF ANY NECESSARY
// SERVICING, REPAIR OR CORRECTION. THIS DISCLAIMER OF WARRANTY CONSTITUTES AN ESSENTIAL
// PART OF THIS LICENSE. NO USE OF ANY COVERED CODE IS AUTHORIZED HEREUNDER EXCEPT UNDER
// THIS DISCLAIMER.
//
// Use at your own risk!
// ==========================================================

#ifdef UNDER_CE

#define INITGUID
#include <windows.h>
#include <GdiPlusEnums.h>
#include <imaging.h>

#include "FreeImage.h"
#include "FreeImageIo.h"
#include "Utilities.h"

#include "stdio.h"

// ==========================================================
// Definitions
// ==========================================================
// TEMP: SUPERSONIC IDs
// {80A280FA-C2A3-4e0c-98BF-67329B22FDBF}
static const GUID CLSID_JPEGDecoder =
{ 0x80a280fa, 0xc2a3, 0x4e0c, { 0x98, 0xbf, 0x67, 0x32, 0x9b, 0x22, 0xfd, 0xbf } };

// {E33AB352-ECF3-437d-BA3F-DC093F0B990C}
static const GUID CLSID_JPEGEncoder =
{ 0xE33AB352, 0xECF3, 0x437d, { 0xba, 0x3f, 0xdc, 0x09, 0x3f, 0x0b, 0x99, 0x0c } };
// TEMP: SUPERSONIC IDs END

#define WINAPI_JPEG_ENC_SEQUENTIAL 0

typedef enum
{
	WINAPI_JPEG_ENC_MAIN_ONLY = 0,
	WINAPI_JPEG_ENC_MAIN,
	WINAPI_JPEG_ENC_THUMB
} WINAPI_JPEG_ENC_MODE;

typedef enum
{
	WINAPI_JPEG_ENC_YUV_444_NONINTERLEAVED, 
	WINAPI_JPEG_ENC_YUV_422_NONINTERLEAVED,
	WINAPI_JPEG_ENC_YUV_420_NONINTERLEAVED,
	WINAPI_JPEG_ENC_YU_YV_422_INTERLEAVED,
	WINAPI_JPEG_ENC_YV_YU_422_INTERLEAVED,
	WINAPI_JPEG_ENC_UY_VY_422_INTERLEAVED,
	WINAPI_JPEG_ENC_VY_UY_422_INTERLEAVED
}WINAPI_JPEG_ENC_YUV_FORMAT;

//Description: Set of information necessary for encoding data through WinCE Imaging API
struct JPEncodeOption
{
	INT32	compress_method;
	INT32	mode;
	INT32	quality;
	INT32	restart_marker;
	INT32	yuv_format;
	INT32	y_width;
	INT32	y_height;
	INT32	exif_flag;
	INT32	u_width;
	INT32	u_height;
	INT32	v_width;
	INT32	v_height;
	INT32	image_width;
	INT32	image_height;
    //INT32   density_unit;
    //INT32   x_density;
    //INT32   y_density;
};

#define JPEG_TEMP_BUFFER_SIZE		4096

// Description: Set of information necessary for decoding data
typedef struct _DecoderInfo
{
    _DecoderInfo()
        :m_bLoadFromFile(false),
        m_pHandle(NULL),
        m_pInputBuffer(NULL),
        m_ulInputBufferSize(0),
        m_ulInputBufferPosition(0)
    {
        memset(m_pTempBuffer, 0, JPEG_TEMP_BUFFER_SIZE);
    } //lint !e1401

    ~_DecoderInfo()
    {} //lint !e1540

    bool            m_bLoadFromFile;                        // Flag if source is File instead of RAM
    fi_handle       m_pHandle;                              // FreeImage Bitmap Handle

    UCHAR*          m_pInputBuffer;                         // Pointer to input memory buffer if source is RAM
    DWORD           m_ulInputBufferSize;                    // Size of input memory buffer if source is RAM
    DWORD           m_ulInputBufferPosition;                // Current position to read from input memory buffer if source is RAM

    UCHAR           m_pTempBuffer[JPEG_TEMP_BUFFER_SIZE];   // Temporary buffer used by decoding library
    std::string     m_strFilePath;
    FreeImageIO     m_IoRoutines;

} DecoderInfo;

typedef std::map<void *, DecoderInfo*>  DecoderInfoMap;     // Typedef for map holding decoder info to allow multi-threaded processing
typedef DecoderInfoMap::value_type      DecoderInfoPair;    // Value pair for decoder info map
DecoderInfoMap m_mapDecoderInfo;


// Description: Set of information necessary for encoding data
typedef struct _EncoderInfo
{
    _EncoderInfo()
        :m_bStoreToFile(false),
        m_pHandle(NULL),
        m_pOutputBuffer(NULL),
        m_ulOutputBufferSize(0),
        m_ulOutputBufferSizeMax(0)
    {
    } //lint !e1401

    ~_EncoderInfo()
    {} //lint !e1540

    bool            m_bStoreToFile;                         // Flag if destination is file instead of RAM
    fi_handle       m_pHandle;                              // FreeImage Bitmap Handle

    UCHAR*          m_pOutputBuffer;                        // Pointer to output memory buffer if destination is RAM
    DWORD           m_ulOutputBufferSize;                   // Actual size of output memory buffer if destination is RAM
    DWORD           m_ulOutputBufferSizeMax;                // Maximum size of output memory buffer if destination is RAM

    UCHAR           m_pTempBuffer[JPEG_TEMP_BUFFER_SIZE];   // Temporary buffer used by encoding library
    std::string     m_strFilePath;
    FreeImageIO     m_IoRoutines;

} EncoderInfo;

typedef std::map<void *, EncoderInfo*>  EncoderInfoMap;     // Typedef for map holding decoder info to allow multi-threaded processing
typedef EncoderInfoMap::value_type      EncoderInfoPair;    // Value pair for decoder info map
EncoderInfoMap m_mapEncoderInfo;

// ==========================================================
// Global Variables
// ==========================================================

// Description: Flag if conversion tables are already initialized
//
static bool s_bConversionTableInitialized = false;

// Description: Color conversion UYVY to RGB: Table for Cr to R conversion
//
static INT32* fs_plCrToRTab;

// Description: Color conversion UYVY to RGB: Table for Cb to B conversion
//
static INT32* fs_plCbToBTab;

// Description: Color conversion UYVY to RGB: Table for Cr to G conversion
//
static INT32* fs_plCrToGTab;

// Description: Color conversion UYVY to RGB: Table for Cb to G conversion
//
static INT32* fs_plCbToGTab;

// Description: Color conversion UYVY to RGB: Table for range limits (main part)
//
static UCHAR* fs_pucRangeLimits8Bit;
static UCHAR* fs_pucRangeLimits6Bit;
static UCHAR* fs_pucRangeLimits5Bit;

// ==========================================================
// Plugin Interface
// ==========================================================

static int s_format_id;


// ==========================================================
// Plugin Implementation
// ==========================================================

static const char * DLL_CALLCONV
Format() 
{
	return "FSJPG";
}

static const char * DLL_CALLCONV
Description() 
{
	return "Freescale Multimedia Framework JPEG lib";
}

static const char * DLL_CALLCONV
Extension() 
{
	return "fsjpg";
}

static const char * DLL_CALLCONV
RegExpr() 
{
	return NULL;
}

static const char * DLL_CALLCONV
MimeType() 
{
	return NULL;
}

static BOOL DLL_CALLCONV
Validate(FreeImageIO *io, fi_handle handle) 
{
	BYTE jpeg_signature[] = { 0xFF, 0xD8 };
	BYTE signature[2] = { 0, 0 };

	io->read_proc(signature, 1, sizeof(jpeg_signature), handle);

	return (memcmp(jpeg_signature, signature, sizeof(jpeg_signature)) == 0);

}

static BOOL DLL_CALLCONV
SupportsExportDepth(int depth) 
{
	return ( (depth == 8) || (depth == 24) );
}

static BOOL DLL_CALLCONV 
SupportsExportType(FREE_IMAGE_TYPE type) 
{
	return (type == FIT_BITMAP) ? TRUE : FALSE;
}

static BOOL DLL_CALLCONV
SupportsICCProfiles() 
{
	return FALSE;
}

static BOOL DLL_CALLCONV
SupportsNoPixels() 
{
	return TRUE;
}

// ----------------------------------------------------------

static void * DLL_CALLCONV
Open(FreeImageIO *io, fi_handle handle, BOOL read) 
{
	return NULL;
}

static void DLL_CALLCONV
Close(FreeImageIO *io, fi_handle handle, void *data) 
{
}

//============================================================================================================
// Using FS Multimedia FW  / Jpeg codec through direct show filter (Win imaging API)
//============================================================================================================

static unsigned short
GetBpp(IBitmapImage* pBitmapImage)
{
    // get bitperpixel value
    unsigned short unBpp = 0;

    PixelFormatID pixFormat;
    pBitmapImage->GetPixelFormatID(&pixFormat);

    switch (pixFormat)
    {
    case PixelFormat1bppIndexed:
        {
            unBpp = 1;
            break;
        }
    case PixelFormat4bppIndexed:
        {
            unBpp = 4;
            break;
        }
    case PixelFormat8bppIndexed:
        {
            unBpp = 8;
            break;
        }
    case PixelFormat16bppRGB555:
    case PixelFormat16bppRGB565:
    case PixelFormat16bppARGB1555:
        {
            unBpp = 16;
            break;
        }
    case PixelFormat24bppRGB:
        {
            unBpp = 24;
            break;
        }
    case PixelFormat32bppRGB:
    case PixelFormat32bppARGB:
    case PixelFormat32bppPARGB:
        {
            unBpp = 32;
            break;
        }
    case PixelFormat48bppRGB:
        {
            unBpp = 48;
            break;
        }
    case PixelFormat64bppARGB:
    case PixelFormat64bppPARGB:
        {
            unBpp = 64;
            break;
        }
    case PixelFormatMax:
    default:
        {
            unBpp = 0;
            break;
        }
    }
    return unBpp;

}

static void
InstallJPEGDecoder(IImagingFactory* pImagingFactory, ImageCodecInfo& ici)
{
    BYTE SigPattern[] = {0xFF, 0xD8};
    BYTE SigMask[] = {0xFF, 0xFF};
  
    memset(&ici, 0x00, sizeof(ici));

    ici.Clsid               = CLSID_JPEGDecoder;
    ici.CodecName           = L"FSL JPG Decoder";
    ici.DllName             = L"fsl_jpeg_img_lib";
    ici.FormatDescription   = L"JPEG file";
    ici.FilenameExtension   = L"*.jpg";
    ici.MimeType            = L"image/jpg";
    ici.Flags               = ImageCodecFlagsDecoder | ImageCodecFlagsBlockingDecode | ImageCodecFlagsSystem;
    ici.Version             = 1;
    ici.SigCount            = 1;
    ici.SigSize             = 2;
    ici.SigPattern          = SigPattern;
    ici.SigMask             = SigMask;

    pImagingFactory->InstallImageCodec(&ici);
}

static FIBITMAP * DLL_CALLCONV
LoadWinAPI (FreeImageIO* io, fi_handle handle, int /*page*/, int flags, void* /*data*/) 
{
    // first verify the input parameters
    int     requested_size      = flags >> 16;	// requested user size in pixels
    BOOL    bHeader_only        = (flags & FIF_LOAD_NOPIXELS) == FIF_LOAD_NOPIXELS;
    BOOL    bUnsupportedFlags   = ((flags & FSJPEG_DECODE_DEFAULT) != FSJPEG_DECODE_DEFAULT) && ((flags & FSJPEG_DECODE_QVGA_TO_VGA) == FSJPEG_DECODE_QVGA_TO_VGA);

    if( bHeader_only || bUnsupportedFlags )
    {
        return NULL;
    }

    IImagingFactory *pImagingFactory = NULL; 
    
    HRESULT hr;

    if (FAILED(hr = CoInitializeEx(NULL, COINIT_MULTITHREADED)))
    {
        //CoInitializeEx failed
        return NULL;
    }

    hr = CoCreateInstance(CLSID_ImagingFactory, 
		NULL, 
		CLSCTX_INPROC_SERVER, 
		IID_IImagingFactory, 
		(void**) &pImagingFactory);
	if (FAILED(hr))
	{
		//Error creating IImaingFactory
		return NULL; 
	}

    ImageCodecInfo  ici;
    ImageInfo ii;

    IImage*         pImage          = NULL;
    IImageSink*     pImageSink      = NULL;
    IStream*        pStream         = NULL;
    IImageDecoder*  pImageDecoder   = NULL;
    IBitmapImage*   pOrigBitmap     = NULL;

    // install FreeScale jpeg decoder
    InstallJPEGDecoder(pImagingFactory, ici);

    // create global handle and stream
    DWORD dwSize = 0, dwRead = 0;
    BYTE* pbMemBuffer = NULL;
    BYTE* pbLocked = NULL;
    HGLOBAL hg = NULL;

    if( IsDefaultIO(io) )
    {
        // this is a FILE handle

        // obtain file size
        fseek((FILE*)handle , 0 , SEEK_END);
        dwSize = ftell((FILE*)handle);
        fseek ( (FILE*)handle , 0 , SEEK_SET ); 
    }
    else
    {
        // this is a memory handle

        FIMEMORYHEADER  *psInfoHeader;
        FIMEMORY        *psFiMemory;

        psFiMemory      = static_cast<FIMEMORY*>(handle);
        psInfoHeader    = reinterpret_cast<FIMEMORYHEADER*>(psFiMemory->data);
        
        pbMemBuffer     = static_cast<BYTE*>(psInfoHeader->data);
        dwSize          = psInfoHeader->datalen;    
    }

    // Open a memory object
    hg = GlobalAlloc(GMEM_MOVEABLE | GMEM_NODISCARD, dwSize);
    if (NULL == hg)
    {
        hr = 0x80000000 + GetLastError();
    }
    else
    {
        // Get a pointer to the memory we just allocated
        pbLocked = (BYTE*) GlobalLock(hg);
        if (NULL == pbLocked)
        {
            hr = 0x80000000 + GetLastError();
        }
        else
        {
            size_t copied = io->read_proc(pbLocked,1,dwSize,(FILE*)handle);

            GlobalUnlock(hg);

            // create stream object on global handle (handle freed afterwards)
            hr = CreateStreamOnHGlobal(hg, TRUE, &pStream);
        }
    }

    if (SUCCEEDED(hr))
    {
        if (SUCCEEDED(hr = pImagingFactory->CreateImageFromStream(pStream, &pImage)))
        {
            //Raw Dumping 
            if ((flags & FSJPEG_DECODE_QVGA_TO_VGA) == FSJPEG_DECODE_QVGA_TO_VGA)
            {
		        hr = pImagingFactory->CreateBitmapFromImage
			        (pImage,640,480,PixelFormat16bppRGB565,InterpolationHintDefault,&pOrigBitmap);
            }
            else
            {
		        hr = pImagingFactory->CreateBitmapFromImage
			        (pImage,0,0,PixelFormat24bppRGB,InterpolationHintDefault,&pOrigBitmap);
            }

            if (SUCCEEDED(hr))
            {
		        hr = pOrigBitmap->QueryInterface(IID_IImageSink, (void**)&pImageSink);
            }
        }
    }

    FIBITMAP *dib = NULL; 

    if (SUCCEEDED(hr))
    {
        pImage->GetImageInfo(&ii);

        dib = FreeImage_AllocateHeader(bHeader_only, ii.Width, ii.Height, GetBpp(pOrigBitmap), FI_RGBA_RED_MASK, FI_RGBA_GREEN_MASK, FI_RGBA_BLUE_MASK);
        
        if(dib)
        {
            RECT rc;
	        BitmapData bd;

            SetRect(&rc, 0, 0, ii.Width, ii.Height);

	        if (SUCCEEDED(hr = pImageSink->GetPixelDataBuffer(&rc, ii.PixelFormat, TRUE, &bd)))
            {
                BITMAPINFOHEADER*   bih       = FreeImage_GetInfoHeader(dib);
                UCHAR*              pucDest   = FreeImage_GetScanLine(dib, 0) + bih->biSizeImage; // scan lines in FreeImage are upside down
                DWORD               ucStride  = FreeImage_GetPitch(dib); // == bd.Stride   in every case (32bit rounding)??

                UCHAR *pucSrc = (UCHAR*)bd.Scan0;

                for (unsigned int i=0; i < bd.Height; ++i)
                {
                    pucDest -= ucStride;
                    memcpy(pucDest, pucSrc, bd.Stride);
                    pucSrc += bd.Stride;
                }
            }

            if (bd.Scan0)
            {
                delete bd.Scan0;
                bd.Scan0 = NULL;
            }
        }
    }

    if (pOrigBitmap)
        pOrigBitmap->Release();

    if (pImageSink)
        pImageSink->Release();

    if (pImage)
        pImage->Release();

    if (pStream)
        pStream->Release();

    if (pImageDecoder)
        pImageDecoder->Release();

    if (pImagingFactory)
    {
        pImagingFactory->UninstallImageCodec(ici.CodecName,ImageCodecFlagsSystem);
        pImagingFactory->Release();
    }

    CoUninitialize();

    return dib;
}

// ----------------------------------------------------------


static void
InstallEncoderCodec(IImagingFactory* pImagingFactory, ImageCodecInfo& ici)
{
    BYTE SigPattern[] = {0xFF, 0xd8};
    BYTE SigMask[] = {0xFF, 0xFF};

    memset(&ici, 0x00, sizeof(ici));

    ici.Clsid = CLSID_JPEGEncoder;

    ici.CodecName           = L"FSL JPG Encoder";
    ici.DllName             = L"fsl_jpeg_enc_img_lib";
    ici.FormatDescription   = L"JPEG file";
    ici.FilenameExtension   = L"*.jpg";
    ici.MimeType            = L"image/jpeg";
    ici.Flags               = ImageCodecFlagsEncoder | ImageCodecFlagsSeekableEncode | ImageCodecFlagsSystem;
    ici.Version             = 1;
    ici.SigCount            = 1;
    ici.SigSize             = 2;
    ici.SigPattern          = SigPattern;
    ici.SigMask             = SigMask;

    pImagingFactory->InstallImageCodec(&ici);
}

// 
static BOOL DLL_CALLCONV 
SaveWinAPI(FreeImageIO *io, FIBITMAP *dib, fi_handle handle, int page, int flags, void *data) 
{
    bool bSuccess = false;

    if ((dib) && (handle)) 
    {
        IImagingFactory *pImagingFactory = NULL; 
        
        HRESULT hr;

        if (FAILED(hr = CoInitializeEx(NULL, COINIT_MULTITHREADED)))
        {
            //CoInitializeEx failed
            return NULL;
        }

        hr = CoCreateInstance(CLSID_ImagingFactory, 
		    NULL, 
		    CLSCTX_INPROC_SERVER, 
		    IID_IImagingFactory, 
		    (void**) &pImagingFactory);
	    if (FAILED(hr))
	    {
		    //Error creating IImaingFactory
		    return NULL; 
	    }

        IImageEncoder* pImageEncoder = NULL;
        IImageSink* pImageSink = NULL;
        IStream* pDstStream = NULL;

        // create empty stream
        CreateStreamOnHGlobal(NULL, TRUE, &pDstStream);

        // install FreeScale jpeg encoder
        ImageCodecInfo ici;
        InstallEncoderCodec(pImagingFactory,ici);

        BITMAPINFOHEADER* bih = FreeImage_GetInfoHeader(dib);

        if (SUCCEEDED(hr = pImagingFactory->CreateImageEncoderToStream(&CLSID_JPEGEncoder,pDstStream,&pImageEncoder)))
        {
            if (SUCCEEDED(hr = pImageEncoder->GetEncodeSink(&pImageSink)))
            {
		        pImageSink->AddRef();
                
                JPEncodeOption stEncodeOptions;

                // Set default encoding parameters
                stEncodeOptions.compress_method         = WINAPI_JPEG_ENC_SEQUENTIAL;
                stEncodeOptions.mode				    = WINAPI_JPEG_ENC_MAIN_ONLY;
                stEncodeOptions.yuv_format			    = WINAPI_JPEG_ENC_UY_VY_422_INTERLEAVED;
                stEncodeOptions.quality			        = flags;
                stEncodeOptions.y_width			        = bih->biWidth;
                stEncodeOptions.y_height			    = bih->biHeight;
                stEncodeOptions.u_width			        = bih->biWidth/2;    
                stEncodeOptions.u_height			    = bih->biHeight;
                stEncodeOptions.v_width			        = bih->biWidth/2;
                stEncodeOptions.v_height			    = bih->biHeight;
                stEncodeOptions.exif_flag			    = 0;		
                stEncodeOptions.image_width             = bih->biWidth; 
                stEncodeOptions.image_height            = bih->biHeight;
                stEncodeOptions.restart_marker	        = 1;
                //stEncodeOptions.density_unit            = 1;
                //stEncodeOptions.x_density               = 96;
                //stEncodeOptions.y_density               = 96;

 				// Push encode option to encode
		        hr = pImageSink->PushRawInfo(&stEncodeOptions);
            }
        }

        if (SUCCEEDED(hr))
        {
            unsigned height     = FreeImage_GetHeight(dib);
            //UCHAR*   pucSrc     = FreeImage_GetScanLine(dib, 0);
            DWORD    ucStride   = FreeImage_GetPitch(dib); // == bd.Stride   in every case ??

            // loop on the scan lines of FIBITMAP object and encode
            for (unsigned int i=0; i < height; ++i)
            {
                hr = pImageSink->PushRawData((UCHAR*)FreeImage_GetScanLine(dib,i)/*pucSrc*/,ucStride);
                //hr = pImageSink->PushRawData(pucSrc,ucStride);
                //pucSrc += ucStride;
            }
        }

        if (SUCCEEDED(hr))
        {
            // write data from stream to handle
            LARGE_INTEGER liZero = {0, 0};
            hr = pDstStream->Seek(liZero, STREAM_SEEK_SET, NULL);

            UCHAR inputbuffer[JPEG_TEMP_BUFFER_SIZE];
            INT32 count = 0;

		    do
		    {
			    count = 0;
			    pDstStream->Read(inputbuffer, JPEG_TEMP_BUFFER_SIZE, (ULONG *)&count);
                
                io->write_proc(inputbuffer,(size_t)count,1,handle);
    			
		    } while (count >= JPEG_TEMP_BUFFER_SIZE);

            bSuccess = true; //sizeofstream == sizeofhandle; ?
        }

        if (pImageEncoder)
            pImageEncoder->Release();

        if (pImageSink)
            pImageSink->Release();

        if (pDstStream)
            pDstStream->Release();

        if (pImagingFactory)
        {
            pImagingFactory->UninstallImageCodec(ici.CodecName, ici.Flags);
            pImagingFactory->Release();
        }
	}

    return bSuccess;
}

static FIBITMAP * DLL_CALLCONV
Load(FreeImageIO *io, fi_handle handle, int page, int flags, void *data) 
{
    std::string strLine;
    return LoadWinAPI(io, handle,page,flags,data);
}

static BOOL DLL_CALLCONV
Save(FreeImageIO *io, FIBITMAP *dib, fi_handle handle, int page, int flags, void *data) 
{
    std::string strLine;
    return SaveWinAPI(io,dib,handle,page,flags,data);
}

static void DLL_CALLCONV
Deinit(void) 
{
}

// ==========================================================
//   Init
// ==========================================================

void DLL_CALLCONV
InitWinAPIJPEG(Plugin *plugin, int format_id) 
{
	s_format_id = format_id;

	plugin->format_proc = Format;
	plugin->description_proc = Description;
	plugin->extension_proc = Extension;
	plugin->regexpr_proc = RegExpr;
	plugin->open_proc = NULL;
	plugin->close_proc = NULL;
	plugin->pagecount_proc = NULL;
	plugin->pagecapability_proc = NULL;
	plugin->load_proc = Load;
	plugin->save_proc = Save;
	plugin->validate_proc = Validate;
	plugin->mime_proc = MimeType;
	plugin->supports_export_bpp_proc = SupportsExportDepth;
	plugin->supports_export_type_proc = SupportsExportType;
	plugin->supports_icc_profiles_proc = NULL;    
    plugin->deinit_proc = Deinit;
}

#endif //#ifdef UNDER_CE
