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
#include "FSLGuids.h"

#include "FreeImage.h"
#include "FreeImageIo.h"
#include "Utilities.h"
#include "../FsJpegLib/FsJpegLookupTables.hpp"
#include "../FsJpegLib/jpeg_dec_interface.h"
#include "../FsJpegLib/jpeg_enc_interface.h"

#include "stdio.h"

// ==========================================================
// Definitions
// ==========================================================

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
// Conversion Table Functions
// ==========================================================

void InitConversionTables(void)
{
    if ( !s_bConversionTableInitialized )
    {
        // Copy pre-generated lookup tables from "global space" to "heap space" for performance reasons
        fs_pucRangeLimits8Bit = (UCHAR *)malloc( sizeof(fs_aucRangeLimits8Bit));
        fs_pucRangeLimits5Bit = (UCHAR *)malloc( sizeof(fs_aucRangeLimits5Bit));
        fs_pucRangeLimits6Bit = (UCHAR *)malloc( sizeof(fs_aucRangeLimits6Bit));
        fs_plCrToRTab = (INT32 *)malloc(sizeof(fs_alCrToRTab));
        fs_plCbToBTab = (INT32 *)malloc(sizeof(fs_alCbToBTab));
        fs_plCrToGTab = (INT32 *)malloc(sizeof(fs_alCrToGTab));
        fs_plCbToGTab = (INT32 *)malloc(sizeof(fs_alCbToGTab));

        memcpy(fs_pucRangeLimits8Bit, fs_aucRangeLimits8Bit, sizeof(fs_aucRangeLimits8Bit));
        memcpy(fs_pucRangeLimits5Bit, fs_aucRangeLimits5Bit, sizeof(fs_aucRangeLimits5Bit));
        memcpy(fs_pucRangeLimits6Bit, fs_aucRangeLimits6Bit, sizeof(fs_aucRangeLimits6Bit));
        memcpy(fs_plCrToRTab, fs_alCrToRTab, sizeof(fs_alCrToRTab));
        memcpy(fs_plCbToBTab, fs_alCbToBTab, sizeof(fs_alCbToBTab));
        memcpy(fs_plCrToGTab, fs_alCrToGTab, sizeof(fs_alCrToGTab));
        memcpy(fs_plCbToGTab, fs_alCbToGTab, sizeof(fs_alCbToGTab));

        s_bConversionTableInitialized = true;
    }
}

void FreeConversionTables(void)
{
    if ( s_bConversionTableInitialized )
    {
        // Copy pre-generated lookup tables from "global space" to "heap space" for performance reasons
        if(fs_pucRangeLimits8Bit!= NULL)
        {
            delete fs_pucRangeLimits8Bit;
        }

        if(fs_pucRangeLimits5Bit!= NULL)
        {
            delete fs_pucRangeLimits5Bit;
        }

        if(fs_pucRangeLimits6Bit!= NULL)
        {
            delete fs_pucRangeLimits6Bit;
        }

        if(fs_plCrToRTab!= NULL)
        {
            delete fs_plCrToRTab;
        }

        if(fs_plCbToBTab!= NULL)
        {
            delete fs_plCbToBTab;
        }

        if(fs_plCrToGTab!= NULL)
        {
            delete fs_plCrToGTab;
        }

        if(fs_plCbToGTab!= NULL)
        {
            delete fs_plCbToGTab;
        }

        s_bConversionTableInitialized = false;
    }
}

// ==========================================================
// Callback Functions for Freescale Multimedia Jpeg lib
// ==========================================================

/** 
    jpegd_get_new_data
*/
UCHAR fsjpegd_get_new_data(UCHAR **ppBuf, DWORD *pLen, DWORD mcu_offset, UCHAR begin_flag, void *obj_ptr)
{
    // Get decoder information containing input buffer info
    DecoderInfo *poDecoderInfo = m_mapDecoderInfo[obj_ptr];
    if ( NULL==poDecoderInfo )
    {
        *ppBuf = NULL;
        return JPEGD_END_OF_FILE;
    }

    // Reset read pointer to beginning of buffer
    if(begin_flag == 1)
    {
        if ( !poDecoderInfo->m_bLoadFromFile )
        {
            poDecoderInfo->m_ulInputBufferPosition = 0;
        }
        else
        {
            poDecoderInfo->m_IoRoutines.seek_proc(poDecoderInfo->m_pHandle, 0, SEEK_SET);
        }        
    }
    
    // Determine amount of data that can be assigned
    if ( !poDecoderInfo->m_bLoadFromFile )
    {
        if ( poDecoderInfo->m_ulInputBufferPosition + JPEG_TEMP_BUFFER_SIZE <= poDecoderInfo->m_ulInputBufferSize )    
        {
            *pLen = JPEG_TEMP_BUFFER_SIZE;
        }
        else
        {
            *pLen = poDecoderInfo->m_ulInputBufferSize - poDecoderInfo->m_ulInputBufferPosition;
        }
    }
    else
    {
        *pLen =  poDecoderInfo->m_IoRoutines.read_proc(poDecoderInfo->m_pTempBuffer, sizeof(UCHAR), JPEG_TEMP_BUFFER_SIZE, poDecoderInfo->m_pHandle);
    }

    // Handle end of JPEG stream
    if (*pLen <= 0)
    {
        *ppBuf = NULL;
        return JPEGD_END_OF_FILE;
    }

    // Assign data
    if ( !poDecoderInfo->m_bLoadFromFile )
    {
        *ppBuf = poDecoderInfo->m_pInputBuffer + poDecoderInfo->m_ulInputBufferPosition;

        poDecoderInfo->m_ulInputBufferPosition += *pLen;
    }
    else
    {
        *ppBuf = poDecoderInfo->m_pTempBuffer;
    }

    return JPEGD_SUCCESS;
}


/** 
    push_output
*/
UCHAR fsjpege_push_output(UCHAR ** out_buf_ptrptr, DWORD *out_buf_len_ptr, UCHAR flush, void * obj_ptr, JPEG_ENC_MODE enc_mode)
{
    // Get encoder information containing buffer info
    EncoderInfo *poEncoderInfo = m_mapEncoderInfo[obj_ptr];
    if ( NULL==poEncoderInfo )
    {
        assert(false);
    }

    // Initialize or copy encoded data from temporary to output buffer
    if(*out_buf_ptrptr == NULL)
    {
        // Initialize MCU row temporary buffer
        *out_buf_ptrptr = poEncoderInfo->m_pTempBuffer;
        *out_buf_len_ptr = JPEG_TEMP_BUFFER_SIZE;
    }
    else if(flush == 1)
    {
        // Encoding is finished, copy remaining data from temporary buffer to output buffer / stream
        if ( !poEncoderInfo->m_bStoreToFile )
        {
            // Check if there is enough memory
            if ( poEncoderInfo->m_ulOutputBufferSize + *out_buf_len_ptr <= poEncoderInfo->m_ulOutputBufferSizeMax )
            {
                memcpy(poEncoderInfo->m_pOutputBuffer+poEncoderInfo->m_ulOutputBufferSize, *out_buf_ptrptr, *out_buf_len_ptr);
                poEncoderInfo->m_ulOutputBufferSize += *out_buf_len_ptr;
            }
            else
            {
                // Output buffer is to small
                assert(false);
                return 0;
            }
        }
        else
        {
            // Check if stream is available
            if ( NULL!=poEncoderInfo->m_pHandle )
            {
                DWORD dwCount = poEncoderInfo->m_IoRoutines.write_proc(*out_buf_ptrptr, sizeof(UCHAR), *out_buf_len_ptr, poEncoderInfo->m_pHandle);

                // Check if bytes could be written to file
                if ( dwCount != *out_buf_len_ptr )
                {
                    // Write error - disk full?
                    assert(false);
                    return 0;
                }
            }
            else
            {
                // Stream is not ready to use
                assert(false);
                return 0;
            }
        }
    }
    else
    {
        // Copy encoded MCU row from temporary buffer to output buffer / stream
        if ( !poEncoderInfo->m_bStoreToFile )
        {
            // Check if there is enough memory
            if ( poEncoderInfo->m_ulOutputBufferSize + JPEG_TEMP_BUFFER_SIZE <= poEncoderInfo->m_ulOutputBufferSizeMax )
            {
                memcpy(poEncoderInfo->m_pOutputBuffer+poEncoderInfo->m_ulOutputBufferSize, *out_buf_ptrptr, JPEG_TEMP_BUFFER_SIZE);
                poEncoderInfo->m_ulOutputBufferSize += JPEG_TEMP_BUFFER_SIZE;
            }
            else
            {
                // Output buffer is to small
                assert(false);
                return 0;
            }
        }
        else
        {
            // Check if stream is available
            if ( NULL!=poEncoderInfo->m_pHandle )
            {                
                DWORD dwCount = poEncoderInfo->m_IoRoutines.write_proc(*out_buf_ptrptr, sizeof(UCHAR), JPEG_TEMP_BUFFER_SIZE, poEncoderInfo->m_pHandle);

                // Check if bytes could be written to file
                if ( dwCount != JPEG_TEMP_BUFFER_SIZE )
                {
                    // Write error - disk full?
                    assert(false);
                    return 0;
                }
            }
            else
            {
                // Stream is not ready to use
                assert(false);
                return 0;
            }
        }
    }

    return 1;
}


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

// ----------------------------------------------------------

static FIBITMAP * DLL_CALLCONV
LoadRegular(FreeImageIO *io, fi_handle handle, int page, int flags, void *data) 
{
    // first verify the input parameters
    int     requested_size      = flags >> 16;	// requested user size in pixels
    BOOL    bHeader_only        = (flags & FIF_LOAD_NOPIXELS) == FIF_LOAD_NOPIXELS;
    BOOL    bUnsupportedFlags   = ((flags & FSJPEG_DECODE_DEFAULT) != FSJPEG_DECODE_DEFAULT) && ((flags & FSJPEG_DECODE_QVGA_TO_VGA) == FSJPEG_DECODE_QVGA_TO_VGA);

    if( bHeader_only || bUnsupportedFlags )
    {
        return NULL;
    }

    if (handle) 
    {
        FIBITMAP *dib = NULL;

        try 
        {
            JPEGD_RET_TYPE          eRet;           // Return value of JPEG decoder functions
            JPEGD_Decoder_Object    oDecObj;        // Decoder object of core decoder library
            JPEGD_Decoder_Info      *poDecInfo;     // Decoder info of core decoder library
            JPEGD_Mem_Alloc_Info    *poDecMemInfo;  // Necessary amount of memory for core decoder library 
            JPEGD_THUMBNAIL_TYPE    eThumbnailType; // Thumbnail type included in JPEG stream

            UCHAR   ucJPEGFileFormat;       // Internal file format of JPEG stream (EXIF / JFIF)
            DWORD   ulExifMinSize = 0;      // Minimum size of the first bit stream buffer

            DWORD   ulMCURowSize;           // Size of temporary buffer
            DWORD   ucStrideOffset;         // Stride offset between DIB scanlines and scanlines in MCU row
            UCHAR   *pucMCUScanline;        // Pointer to scanlines in MCU row



            DecoderInfo     oDecoderInfo;
            FIMEMORYHEADER  *psInfoHeader;
            FIMEMORY        *psFiMemory;

            oDecoderInfo.m_pHandle       = handle;

            if( IsDefaultIO(io) )
            {
                oDecoderInfo.m_bLoadFromFile    = true;
                SetDefaultIO(&oDecoderInfo.m_IoRoutines);
            }
            else
            {
                psFiMemory      = static_cast<FIMEMORY*>(handle);
                psInfoHeader    = reinterpret_cast<FIMEMORYHEADER*>(psFiMemory->data);
                oDecoderInfo.m_pInputBuffer         = static_cast<UCHAR*>(psInfoHeader->data);
                oDecoderInfo.m_ulInputBufferSize    = psInfoHeader->datalen;
                oDecoderInfo.m_bLoadFromFile        = false;

                // set the IO methods (which are hopefully the Memory IO's)
                oDecoderInfo.m_IoRoutines.read_proc = io->read_proc;
                oDecoderInfo.m_IoRoutines.seek_proc = io->seek_proc;
                oDecoderInfo.m_IoRoutines.tell_proc = io->tell_proc;
                oDecoderInfo.m_IoRoutines.write_proc = io->write_proc;
            }

            // Store decode information for later use in callback function
            m_mapDecoderInfo.insert(DecoderInfoPair((void *)&oDecObj, &oDecoderInfo));

            // Register callback function
            eRet = jpegd_register_jpegd_get_new_data(&fsjpegd_get_new_data,&oDecObj);
            if (eRet != JPEGD_ERR_NO_ERROR)
            {
                m_mapDecoderInfo.erase((void *)&oDecObj);
                return NULL;
            }

            // Get information about JPEG stream (JFIF/EXIF, thumbnail present, and ulExifMinSize
            eRet = jpegd_get_file_info (&oDecObj, &ucJPEGFileFormat, &eThumbnailType, &ulExifMinSize);
            if (eRet != JPEGD_ERR_NO_ERROR)
            {
                m_mapDecoderInfo.erase((void *)&oDecObj);
                return NULL;
            }
            poDecInfo = &oDecObj.dec_info;

            oDecObj.dec_param.dct_method        = JPEGD_IDCT_FAST;      // Use fast integer method
            oDecObj.dec_param.exif_info_needed  = 0;                    // skip EXIF tags
            oDecObj.dec_param.decoding_mode     = JPEGD_PRIMARY;        // decode main image (not thumbnail)
            oDecObj.dec_param.desired_output_width  = (WORD)0;          // desired output width
            oDecObj.dec_param.desired_output_height = (WORD)0;          // desired output height
            oDecObj.dec_param.output_format     = JPEGD_OFMT_BGR_888;   // 24bpp BGR Bitmap
            

            // Ask how much memory core library needs to decode image
            eRet = jpegd_query_dec_mem (&oDecObj);
            if (eRet != JPEGD_ERR_NO_ERROR)
            {
                m_mapDecoderInfo.erase((void *)&oDecObj);
                return NULL;
            }
            poDecMemInfo = &oDecObj.mem_info;

            // Allocate required memory
            for (int i=0; i<poDecMemInfo->num_reqs; i++)
            {
                poDecMemInfo->mem_info_sub[i].ptr = (void *)malloc(poDecMemInfo->mem_info_sub[i].size);
            }

            // Initialize JPEG decoder
            eRet = jpegd_decoder_init (&oDecObj);
            if (eRet != JPEGD_ERR_NO_ERROR)
            {
                m_mapDecoderInfo.erase((void *)&oDecObj);

                for (int i=0; i<poDecMemInfo->num_reqs; i++)
                {
                    free(poDecMemInfo->mem_info_sub[i].ptr);
                }
                if(NULL != dib) 
                {
                    FreeImage_Unload(dib);
                }

                return NULL;
            }

            // verify if the caller requests a scaling
            if( requested_size > 0)
            {
                if(requested_size != oDecObj.dec_info.actual_output_width)
                {
                    m_mapDecoderInfo.erase((void *)&oDecObj);

                    for (int i=0; i<poDecMemInfo->num_reqs; i++)
                    {
                        free(poDecMemInfo->mem_info_sub[i].ptr);
                    }
                    if(NULL != dib) 
                    {
                        FreeImage_Unload(dib);
                    }

                    return NULL;
                }
            }
           
            /* ----------------REGULAR decoding -------------------------*/
            DWORD   lMCURowStridePixels;    // Stride of MCU row in pixel
            UCHAR   *pucDest;               // Pointer to current position when decoding to DIB
            UCHAR   *pucMCURow;             // Temporary buffer that holds one decoded MCU row

            // regular decoding
            // RGB or greyscale image
            dib = FreeImage_AllocateHeader(bHeader_only, poDecInfo->actual_output_width,  poDecInfo->actual_output_height, 8 * poDecInfo->num_components, FI_RGBA_RED_MASK, FI_RGBA_GREEN_MASK, FI_RGBA_BLUE_MASK);
            if(!dib)
            {
                m_mapDecoderInfo.erase((void *)&oDecObj);

                for (int i=0; i<poDecMemInfo->num_reqs; i++)
                {
                    free(poDecMemInfo->mem_info_sub[i].ptr);
                }

                return NULL;
            }

            if (poDecInfo->num_components == 1) 
            {
                // build a greyscale palette
                RGBQUAD *colors = FreeImage_GetPalette(dib);

                for (int i = 0; i < 256; i++) 
                {
                    colors[i].rgbRed   = (BYTE)i;
                    colors[i].rgbGreen = (BYTE)i;
                    colors[i].rgbBlue  = (BYTE)i;
                }
            }

            // Initialize decoding helper variables / pointers
            BITMAPINFOHEADER *bih   = FreeImage_GetInfoHeader(dib);
            pucDest                 = FreeImage_GetScanLine(dib, 0) + bih->biSizeImage;
            ucStrideOffset          = FreeImage_GetPitch(dib) - (3*poDecInfo->actual_output_width);            
            lMCURowStridePixels     = poDecInfo->actual_output_width;

            // Allocate decoding temporary MCU buffer (most likely 8 pixels height)
            ulMCURowSize = poDecInfo->max_lines * poDecInfo->actual_output_width*3;
            pucMCURow = new UCHAR[ulMCURowSize];

            // Decode complete JPEG stream
            do
            {
                // Decode one MCU row
                eRet = jpegd_decode_mcu_row (&oDecObj, (UCHAR **)&pucMCURow, (LONG *)&lMCURowStridePixels);
                if (eRet == JPEGD_ERR_SUSPENDED)
                {
                    continue;
                }
                if (eRet != JPEGD_ERR_NO_ERROR)
                {
                    break;
                }

                // Copy all scanlines to DIB buffer
                pucMCUScanline = pucMCURow;
                for (int i=0;i<(poDecInfo->num_lines); i++)
                {
                    pucDest -= (ucStrideOffset + 3 * poDecInfo->actual_output_width);
                    memcpy(pucDest, pucMCUScanline, 3*poDecInfo->actual_output_width);
                    pucMCUScanline += 3 * poDecInfo->actual_output_width ;
                }
            } while (poDecInfo->output_scanline < poDecInfo->actual_output_height);

            // Free memory of temporary MCU buffer
            delete[] pucMCURow;
            pucMCURow = NULL;
       
        /* ----------------End decoding -------------------------*/

            // Free memory used by core decoding library
            for (int i=0; i<poDecMemInfo->num_reqs; i++)
            {
                free(poDecMemInfo->mem_info_sub[i].ptr);
            }

            // Erase decoder info for callback functions
            m_mapDecoderInfo.erase((void *)&oDecObj);

            return dib;
        }
        catch (...) 
        {
            if(NULL != dib) 
            {
                FreeImage_Unload(dib);
            }
            return NULL;
        }
    }
    else
    {
        // no valid handle
        return NULL;
    }
}

// ----------------------------------------------------------

static FIBITMAP * DLL_CALLCONV
LoadUpscaled(FreeImageIO *io, fi_handle handle, int page, int flags, void *data) 
{
    // first verify the input parameters
    int     requested_size      = flags >> 16;	// requested user size in pixels
    BOOL    bHeader_only        = (flags & FIF_LOAD_NOPIXELS) == FIF_LOAD_NOPIXELS;
    BOOL    bUnsupportedFlags   = ((flags & FSJPEG_DECODE_DEFAULT) != FSJPEG_DECODE_DEFAULT) && ((flags & FSJPEG_DECODE_QVGA_TO_VGA) == FSJPEG_DECODE_QVGA_TO_VGA);

    if( bHeader_only || bUnsupportedFlags )
    {
        return NULL;
    }

    if (handle) 
    {
        FIBITMAP *dib = NULL;

        try 
        {
            JPEGD_RET_TYPE          eRet;           // Return value of JPEG decoder functions
            JPEGD_Decoder_Object    oDecObj;        // Decoder object of core decoder library
            JPEGD_Decoder_Info      *poDecInfo;     // Decoder info of core decoder library
            JPEGD_Mem_Alloc_Info    *poDecMemInfo;  // Necessary amount of memory for core decoder library 
            JPEGD_THUMBNAIL_TYPE    eThumbnailType; // Thumbnail type included in JPEG stream

            UCHAR   ucJPEGFileFormat;       // Internal file format of JPEG stream (EXIF / JFIF)
            DWORD   ulExifMinSize = 0;      // Minimum size of the first bit stream buffer

            DecoderInfo     oDecoderInfo;
            FIMEMORYHEADER  *psInfoHeader;
            FIMEMORY        *psFiMemory;

            oDecoderInfo.m_pHandle       = handle;


            psFiMemory      = static_cast<FIMEMORY*>(handle);
            psInfoHeader    = reinterpret_cast<FIMEMORYHEADER*>(psFiMemory->data);
            oDecoderInfo.m_pInputBuffer         = static_cast<UCHAR*>(psInfoHeader->data);
            oDecoderInfo.m_ulInputBufferSize    = psInfoHeader->datalen;
            oDecoderInfo.m_bLoadFromFile        = false;

            // set the IO methods (which are hopefully the Memory IO's)
            oDecoderInfo.m_IoRoutines.read_proc = io->read_proc;
            oDecoderInfo.m_IoRoutines.seek_proc = io->seek_proc;
            oDecoderInfo.m_IoRoutines.tell_proc = io->tell_proc;
            oDecoderInfo.m_IoRoutines.write_proc = io->write_proc;


            // Store decode information for later use in callback function
            m_mapDecoderInfo.insert(DecoderInfoPair((void *)&oDecObj, &oDecoderInfo));

            // Register callback function
            eRet = jpegd_register_jpegd_get_new_data(&fsjpegd_get_new_data,&oDecObj);
            if (eRet != JPEGD_ERR_NO_ERROR)
            {
                m_mapDecoderInfo.erase((void *)&oDecObj);
                return NULL;
            }

            // Get information about JPEG stream (JFIF/EXIF, thumbnail present, and ulExifMinSize
            eRet = jpegd_get_file_info (&oDecObj, &ucJPEGFileFormat, &eThumbnailType, &ulExifMinSize);
            if (eRet != JPEGD_ERR_NO_ERROR)
            {
                m_mapDecoderInfo.erase((void *)&oDecObj);
                return NULL;
            }
            poDecInfo = &oDecObj.dec_info;


            oDecObj.dec_param.dct_method        = JPEGD_IDCT_FAST;      // Use fast integer method
            oDecObj.dec_param.exif_info_needed  = 0;                    // skip EXIF tags
            oDecObj.dec_param.decoding_mode     = JPEGD_PRIMARY;        // decode main image (not thumbnail)
            oDecObj.dec_param.desired_output_width  = (WORD)0;          // desired output width
            oDecObj.dec_param.desired_output_height = (WORD)0;          // desired output height
            oDecObj.dec_param.output_format     = JPEGD_OFMT_ENC_IMAGE_FMT;   // Same as encoded image format (hopefully YUV422...)
     

            // Ask how much memory core library needs to decode image
            eRet = jpegd_query_dec_mem (&oDecObj);
            if (eRet != JPEGD_ERR_NO_ERROR)
            {
                m_mapDecoderInfo.erase((void *)&oDecObj);
                return NULL;
            }
            poDecMemInfo = &oDecObj.mem_info;

            // Allocate required memory
            for (int i=0; i<poDecMemInfo->num_reqs; i++)
            {
                poDecMemInfo->mem_info_sub[i].ptr = (void *)malloc(poDecMemInfo->mem_info_sub[i].size);
            }

            // Initialize JPEG decoder
            eRet = jpegd_decoder_init (&oDecObj);
            if (eRet != JPEGD_ERR_NO_ERROR)
            {
                m_mapDecoderInfo.erase((void *)&oDecObj);

                for (int i=0; i<poDecMemInfo->num_reqs; i++)
                {
                    free(poDecMemInfo->mem_info_sub[i].ptr);
                }
                if(NULL != dib) 
                {
                    FreeImage_Unload(dib);
                }

                return NULL;
            }

            // verify if the caller requests a scaling
            if( requested_size > 0)
            {
                if(requested_size != oDecObj.dec_info.actual_output_width)
                {
                    m_mapDecoderInfo.erase((void *)&oDecObj);

                    for (int i=0; i<poDecMemInfo->num_reqs; i++)
                    {
                        free(poDecMemInfo->mem_info_sub[i].ptr);
                    }
                    if(NULL != dib) 
                    {
                        FreeImage_Unload(dib);
                    }

                    return NULL;
                }
            }

                WORD  *punDest;  // Pointer to current position when decoding to RGB565

                UCHAR *pucMCURow[3];                // Temporary buffer that holds one decoded MCU row
                UCHAR *pucMCUScanlineY;             // Pointer to scanlines in MCU row for Y component
                UCHAR *pucMCUScanlineU;             // Pointer to scanlines in MCU row for U component
                UCHAR *pucMCUScanlineV;             // Pointer to scanlines in MCU row for V component
                INT32 lMCURowStridePixels[3];       // Stride of MCU row in pixel

                // Local variable declarations for color conversion
                register UCHAR *pucRangeLimitsMainA;    // Table for range limits (main part)
                register UCHAR *pucRangeLimitsMainB;    // Table for range limits (main part)
                register INT32 *plCrToRTab;		        // Table for Cr to R conversion
                register INT32 *plCbToBTab;		        // Table for Cb to B conversion
                register INT32 *plCrToGTab;		        // Table for Cr to G conversion
                register INT32 *plCbToGTab;		        // Table for Cb to G conversion

                // Set pointer to lookup table for conversion
                InitConversionTables();
                pucRangeLimitsMainA = fs_pucRangeLimits5Bit + (UCHAR_MAX+1);
                pucRangeLimitsMainB = fs_pucRangeLimits6Bit + (UCHAR_MAX+1);
                plCrToRTab = fs_plCrToRTab;
                plCbToBTab = fs_plCbToBTab;
                plCrToGTab = fs_plCrToGTab;
                plCbToGTab = fs_plCbToGTab;

                // Check for valid format of JPEG frame: QVGA 320x240 (or cropped) in YUV422
                if ( poDecInfo->actual_output_width>320 ||
                    poDecInfo->actual_output_height>240 ||
                    poDecInfo->num_components!=3 ||
                    poDecInfo->comp_info[0].h_samp!=2 ||
                    poDecInfo->comp_info[1].h_samp!=1 ||
                    poDecInfo->comp_info[2].h_samp!=1 )
                {
                    m_mapDecoderInfo.erase((void *)&oDecObj);

                    for (int i=0; i<poDecMemInfo->num_reqs; i++)
                    {
                        free(poDecMemInfo->mem_info_sub[i].ptr);
                    }

                    return NULL;
                }

                // Allocate memory for the new VGA bitmap
                dib = FreeImage_AllocateHeader(bHeader_only, 2*poDecInfo->actual_output_width,  2*poDecInfo->actual_output_height, 24/*16bpp*/);
                if(!dib)
                {
                    m_mapDecoderInfo.erase((void *)&oDecObj);

                    for (int i=0; i<poDecMemInfo->num_reqs; i++)
                    {
                        free(poDecMemInfo->mem_info_sub[i].ptr);
                    }
                    if(NULL != dib) 
                    {
                        FreeImage_Unload(dib);
                    }

                    return NULL;
                }

                // Initialize decoding helper variables / pointers
                BITMAPINFOHEADER *bih = FreeImage_GetInfoHeader(dib);
                punDest = (WORD*) FreeImage_GetBits(dib); //(WORD*)FreeImage_GetScanLine(dib, 0);// + bih->biSizeImage;
                lMCURowStridePixels[0] = poDecInfo->comp_info[0].actual_output_width;
                lMCURowStridePixels[1] = poDecInfo->comp_info[1].actual_output_width;
                lMCURowStridePixels[2] = poDecInfo->comp_info[2].actual_output_width;

                // Allocate decoding temporary MCU buffer (most likely 8 pixels height)
                pucMCURow[0] = new UCHAR[poDecInfo->max_lines*lMCURowStridePixels[0]];
                pucMCURow[1] = new UCHAR[poDecInfo->max_lines*lMCURowStridePixels[1]];
                pucMCURow[2] = new UCHAR[poDecInfo->max_lines*lMCURowStridePixels[2]];

                DWORD dwCount = 0;

                // Decode complete JPEG stream and upscale and color convert in 1 step
                do
                {
                    // JPEG DECODING: Decode one MCU row
                    eRet = jpegd_decode_mcu_row (&oDecObj, (UCHAR **)pucMCURow, (JPEGD_INT32*)lMCURowStridePixels);
                    if (eRet == JPEGD_ERR_SUSPENDED)
                    {
                        continue;
                    }
                    if (eRet != JPEGD_ERR_NO_ERROR)
                    {
                        break;
                    }

                    // JPEG DECODING: The decoded MCU data is divided into the three components Y, Cb, Cr with their own buffers (4:2:2)
                    pucMCUScanlineY = pucMCURow[0];
                    pucMCUScanlineU = pucMCURow[1];
                    pucMCUScanlineV = pucMCURow[2];
                    for (int i=0; i <(poDecInfo->num_lines); i++)
                    {
                        // Iterate from start to end in destination buffer because destination RGB-565 is top-down

                        // JPEG DECODING: Iterate trough the decoded MCU row
                        for ( DWORD u=0; u < poDecInfo->actual_output_width; u++ )
                        {
                            // COLOR CONVERSION: Get RGB components from YCbCr-to-RGB565 lookup tables
                            *punDest =                                                                                                                          // RRRRRGGGGGGBBBBB
                                (pucRangeLimitsMainA[*pucMCUScanlineY + plCrToRTab[*pucMCUScanlineV]]                                                                  << 11) | //R
                                (pucRangeLimitsMainB[*pucMCUScanlineY +((INT32) FS_RIGHT_SHIFT(plCbToGTab[*pucMCUScanlineU] + plCrToGTab[*pucMCUScanlineV],FS_SCALEBITS))] <<  5) | //G
                                (pucRangeLimitsMainA[*pucMCUScanlineY + plCbToBTab[*pucMCUScanlineU]]                                                                       );  //B
                            ++punDest;

                            // 2x UPSAMPLING: Duplicate pixel
                            *punDest = *(punDest-1);
                            ++punDest;

                            // JPEG DECODING: Get next Y pixel in decoded YCbCr components
                            ++pucMCUScanlineY;

                            // JPEG DECODING: Format is 4:2:2
                            if ( u%2 )
                            {
                                ++pucMCUScanlineU;
                                ++pucMCUScanlineV;
                            }
                        }

                        // 2x UPSAMPLING: Duplicate decoded row
                        memcpy(punDest, punDest - poDecInfo->actual_output_width, 2*poDecInfo->actual_output_width);     
                        punDest += poDecInfo->actual_output_width;
                    }
                } while (poDecInfo->output_scanline < poDecInfo->actual_output_height);

                // Free memory of temporary MCU buffer
                delete[] pucMCURow[0];
                delete[] pucMCURow[1];
                delete[] pucMCURow[2];
                pucMCURow[0] = NULL;
                pucMCURow[1] = NULL;
                pucMCURow[2] = NULL;
           
            /* ----------------End decoding -------------------------*/

            // Free memory used by core decoding library
            for (int i=0; i<poDecMemInfo->num_reqs; i++)
            {
                free(poDecMemInfo->mem_info_sub[i].ptr);
            }

            // Erase decoder info for callback functions
            m_mapDecoderInfo.erase((void *)&oDecObj);

            return dib;
        }
        catch (...) 
        {
            if(NULL != dib) 
            {
                FreeImage_Unload(dib);
            }
            return NULL;
        }
    }
    else
    {
        // no valid handle
        return NULL;
    }
}

// ----------------------------------------------------------

static FIBITMAP * DLL_CALLCONV
LoadStatic(FreeImageIO *io, fi_handle handle, int page, int flags, void *data) 
{
	// first verify the input parameters
	int     requested_size      = flags >> 16;	// requested user size in pixels
    BOOL    bHeader_only        = (flags & FIF_LOAD_NOPIXELS) == FIF_LOAD_NOPIXELS;
	BOOL    bUnsupportedFlags   = ((flags & FSJPEG_DECODE_DEFAULT) != FSJPEG_DECODE_DEFAULT) && ((flags & FSJPEG_DECODE_QVGA_TO_VGA) == FSJPEG_DECODE_QVGA_TO_VGA);
   

    if((flags & FSJPEG_DECODE_QVGA_TO_VGA) == FSJPEG_DECODE_QVGA_TO_VGA)          
    {
        return LoadUpscaled(io, handle, page, flags, data);
    }
    else
    {
        return LoadRegular(io, handle, page, flags, data);
    }
    
}

static BOOL DLL_CALLCONV
SaveStatic(FreeImageIO *io, FIBITMAP *dib, fi_handle handle, int page, int flags, void *data) 
{
    if ((dib) && (handle)) 
    {
        try 
        {
            JPEG_ENC_RET_TYPE       eRet;               // Return value of JPEG encoder functions
            jpeg_enc_object         oEncObj;            // Encoder object of core decoder library
            jpeg_enc_memory_infos   oEncMemInfo;        // List of necessary amount of memory for core encoder library
            UCHAR                   ucEncMemInfoNum;    // Number of memory information in list
            jpeg_enc_memory_info    *poEncMemInfo;      // Necessary amount of memory for core encoder library 

            WORD unWidth    = FreeImage_GetWidth(dib);
            WORD unHeight   = FreeImage_GetHeight(dib);

            EncoderInfo oEncoderInfo;// Information about destination buffer and current encoder object

            FIMEMORYHEADER  *psInfoHeader;
            FIMEMORY        *psFiMemory;

            oEncoderInfo.m_pHandle       = handle;

            if( IsDefaultIO(io) )
            {
                oEncoderInfo.m_bStoreToFile = true;
                SetDefaultIO(&oEncoderInfo.m_IoRoutines);
            }
            else
            {
                psFiMemory      = static_cast<FIMEMORY*>(handle);
                psInfoHeader    = reinterpret_cast<FIMEMORYHEADER*>(psFiMemory->data);
                oEncoderInfo.m_pOutputBuffer        = static_cast<UCHAR*>(psInfoHeader->data);
                oEncoderInfo.m_ulOutputBufferSize   = 0; // start with an empty output buffer
                oEncoderInfo.m_ulOutputBufferSizeMax = psInfoHeader->datalen;
                
                // set the IO methods (which are hopefully the Memory IO's)
                oEncoderInfo.m_IoRoutines.read_proc = io->read_proc;
                oEncoderInfo.m_IoRoutines.seek_proc = io->seek_proc;
                oEncoderInfo.m_IoRoutines.tell_proc = io->tell_proc;
                oEncoderInfo.m_IoRoutines.write_proc = io->write_proc;
            }

            // Store encoder information for later use in callback function
            m_mapEncoderInfo.insert(EncoderInfoPair((void *)&oEncObj, &oEncoderInfo));

            // Set default encoding parameters
            oEncObj.parameters.compression_method   = JPEG_ENC_SEQUENTIAL;
            oEncObj.parameters.mode				    = JPEG_ENC_MAIN_ONLY;
            oEncObj.parameters.yuv_format			= JPEG_ENC_UY_VY_422_INTERLEAVED;
            oEncObj.parameters.quality			    = flags;
            oEncObj.parameters.y_width			    = unWidth;      
            oEncObj.parameters.y_height			    = unHeight; 
            // see library documentation on page 11 (Application Programmers Interface for JPEG Encoder)
            // If Y width (y_width) is odd, the application has to pass (u_width) and (v_width) as follows
            // d.3) JPEG_ENC_UY_VY_422_INTERLEAVED u_width = y_width/2 + 1;  v_width = y_width/2 
            if(unWidth % 2 > 0)
                oEncObj.parameters.u_width			= unWidth/2 + 1;
            else
                oEncObj.parameters.u_width			= unWidth/2;
            oEncObj.parameters.u_height			    = unHeight;     
            oEncObj.parameters.v_width			    = unWidth/2;    
            oEncObj.parameters.v_height			    = unHeight;    
            oEncObj.parameters.exif_flag			= 0;		
            oEncObj.parameters.primary_image_width  = unWidth;      
            oEncObj.parameters.primary_image_height = unHeight;    
            oEncObj.parameters.restart_markers	    = 1;
            oEncObj.parameters.jfif_params.density_unit = 1;    // dpi
            oEncObj.parameters.jfif_params.X_density = 96;
            oEncObj.parameters.jfif_params.Y_density = 96;

            // Set callback function
            oEncObj.jpeg_enc_push_output = fsjpege_push_output;

            // Ask how much memory core library needs to encode image
            eRet = jpeg_enc_query_mem_req(&oEncObj);
            if(eRet != JPEG_ENC_ERR_NO_ERROR)
            {
                return FALSE;
            }
            memcpy((void *)&oEncMemInfo, (void *)&oEncObj.mem_infos, sizeof(jpeg_enc_memory_infos));

            // Allocate required memory
            ucEncMemInfoNum = oEncObj.mem_infos.no_entries;
            for(int i=0; i<ucEncMemInfoNum; i++)
            {
                poEncMemInfo = &(oEncObj.mem_infos.mem_info[i]);
                poEncMemInfo->memptr = (void *) malloc((poEncMemInfo->size+0x00000008)); // Add 8 bytes padding for memory alignment
                oEncMemInfo.mem_info[i].memptr = poEncMemInfo->memptr;
                if(poEncMemInfo->memptr==NULL)
                {
                    for (int k=0; k<i ; k++) 
                    { 
                        poEncMemInfo = &(oEncObj.mem_infos.mem_info[k]); 
                        free(poEncMemInfo->memptr); 
                    }

                    return FALSE;
                }
                else
                {
                    // Adjust pointer to memory boundaries for performance reasons
                    switch (poEncMemInfo->alignment)
                    {
                    case JPEG_ENC_ALIGN_64_BIT:
                        poEncMemInfo->memptr = (void *)(((int)poEncMemInfo->memptr + 0x00000007) & 0xFFFFFFF8);
                        break;
                    case JPEG_ENC_ALIGN_32BIT:
                        poEncMemInfo->memptr = (void *)(((int)poEncMemInfo->memptr + 0x00000003) & 0xFFFFFFF4);
                        break;
                    case JPEG_ENC_ALIGN_16BIT:
                        poEncMemInfo->memptr = (void *)(((int)poEncMemInfo->memptr + 0x00000001) & 0xFFFFFFF2);
                        break;
                    case JPEG_ENC_ALIGN_8BIT:
                    default: 
                        break;
                    }
                }
            }

            // Initialize JPEG encoder
            eRet = jpeg_enc_init(&oEncObj);
            if(eRet != JPEG_ENC_ERR_NO_ERROR)
            {
                for (int i=0; i<ucEncMemInfoNum; i++) 
                { 
                    poEncMemInfo = &(oEncObj.mem_infos.mem_info[i]); 
                    free(poEncMemInfo->memptr); 
                }

                return FALSE;
            }

            // Encode whole UYVY frame
            eRet = jpeg_enc_encodeframe(&oEncObj, (UCHAR*)FreeImage_GetBits(dib)/*poSrcUYVY->m_pucData*/, NULL, NULL, NULL);
            if(eRet != JPEG_ENC_ERR_ENCODINGCOMPLETE)
            {
                for (int i=0; i<ucEncMemInfoNum; i++) 
                { 
                    poEncMemInfo = &(oEncObj.mem_infos.mem_info[i]); 
                    free(poEncMemInfo->memptr); 
                }

                return FALSE;
            }

            if(! IsDefaultIO(io) )
            {
                // update the parameters if not stored in a file
                psInfoHeader->curpos = oEncoderInfo.m_ulOutputBufferSize;
            }
            
            // Free memory used by core encoding library
            for (int i=0; i<ucEncMemInfoNum; i++) 
            { 
                poEncMemInfo = &(oEncObj.mem_infos.mem_info[i]); 
                free(poEncMemInfo->memptr); 
            }

            // Erase encoder info for callback functions
            m_mapEncoderInfo.erase((void *)&oEncObj);

            return TRUE;
        } 
        catch (const char *text) 
        {
			FreeImage_OutputMessageProc(s_format_id, text);
			return FALSE;
		} 
        catch (FREE_IMAGE_FORMAT) 
        {
			return FALSE;
		}
	}


	return FALSE;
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
    hg = GlobalAlloc(GMEM_MOVEABLE, dwSize);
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
                stEncodeOptions.compress_method         = JPEG_ENC_SEQUENTIAL;
                stEncodeOptions.mode				    = JPEG_ENC_MAIN_ONLY;
                stEncodeOptions.yuv_format			    = JPEG_ENC_UY_VY_422_INTERLEAVED;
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
    // Using FS Multimedia FW  / Jpeg codec directly, from statically linked library
    return LoadStatic(io, handle,page,flags,data);
}

static BOOL DLL_CALLCONV
Save(FreeImageIO *io, FIBITMAP *dib, fi_handle handle, int page, int flags, void *data) 
{
    // Using FS Multimedia FW  / Jpeg codec directly, from statically linked library
    return SaveStatic(io,dib,handle,page,flags,data);
}

static void DLL_CALLCONV
Deinit(void) 
{
    FreeConversionTables();
}

// ==========================================================
//   Init
// ==========================================================

void DLL_CALLCONV
InitFsJPEG(Plugin *plugin, int format_id) 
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
