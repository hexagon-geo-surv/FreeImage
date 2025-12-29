// ==========================================================
// JPEG lossless transformations
//
// Design and implementation by
// - Petr Pytelka (pyta@lightcomp.com)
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

extern "C" {
#define XMD_H
#undef FAR
#include <setjmp.h>

#include "../LibJPEG/jinclude.h"
#include "../LibJPEG/jpeglib.h"
#include "../LibJPEG/jerror.h"
#include "../LibJPEG/transupp.h"
}

#include "FreeImage.h"
#include "Utilities.h"

// ----------------------------------------------------------
//   hash tables for jpeg quality
// ----------------------------------------------------------

// Description: Quantization hash table for JPEG quality detection for color images
unsigned int ulHashYCbCr[101] =
{
    1020, 1015,  932,  848,  780,  735,  702,  679,  660,  645,
    632,  623,  613,  607,  600,  594,  589,  585,  581,  571,
    555,  542,  529,  514,  494,  474,  457,  439,  424,  410,
    397,  386,  373,  364,  351,  341,  334,  324,  317,  309,
    299,  294,  287,  279,  274,  267,  262,  257,  251,  247,
    243,  237,  232,  227,  222,  217,  213,  207,  202,  198,
    192,  188,  183,  177,  173,  168,  163,  157,  153,  148,
    143,  139,  132,  128,  125,  119,  115,  108,  104,   99,
    94,   90,   84,   79,   74,   70,   64,   59,   55,   49,
    45,   40,   34,   30,   25,   20,   15,   11,    6,    4,
    0
};

// Description: Quantization sums table for JPEG quality detection for color images
unsigned int ulSumsYCbCr[101] =
{
    32640, 32635, 32266, 31495, 30665, 29804, 29146, 28599, 28104,
    27670, 27225, 26725, 26210, 25716, 25240, 24789, 24373, 23946,
    23572, 22846, 21801, 20842, 19949, 19121, 18386, 17651, 16998,
    16349, 15800, 15247, 14783, 14321, 13859, 13535, 13081, 12702,
    12423, 12056, 11779, 11513, 11135, 10955, 10676, 10392, 10208,
    9928,  9747,  9564,  9369,  9193,  9017,  8822,  8639,  8458,
    8270,  8084,  7896,  7710,  7527,  7347,  7156,  6977,  6788,
    6607,  6422,  6236,  6054,  5867,  5684,  5495,  5305,  5128,
    4945,  4751,  4638,  4442,  4248,  4065,  3888,  3698,  3509,
    3326,  3139,  2957,  2775,  2586,  2405,  2216,  2037,  1846,
    1666,  1483,  1297,  1109,   927,   735,   554,   375,   201,
    128,     0
};

// Description: Quantization hash table for JPEG quality detection for grayscale images
unsigned int ulHashY[101] =
{
    510,  505,  422,  380,  355,  338,  326,  318,  311,  305,
    300,  297,  293,  291,  288,  286,  284,  283,  281,  280,
    279,  278,  277,  273,  262,  251,  243,  233,  225,  218,
    211,  205,  198,  193,  186,  181,  177,  172,  168,  164,
    158,  156,  152,  148,  145,  142,  139,  136,  133,  131,
    129,  126,  123,  120,  118,  115,  113,  110,  107,  105,
    102,  100,   97,   94,   92,   89,   87,   83,   81,   79,
    76,   74,   70,   68,   66,   63,   61,   57,   55,   52,
    50,   48,   44,   42,   39,   37,   34,   31,   29,   26,
    24,   21,   18,   16,   13,   11,    8,    6,    3,    2,
    0
};

// Description: Quantization sums table for JPEG quality detection for grayscale images
unsigned int ulSumsY[101] =
{
    16320, 16315, 15946, 15277, 14655, 14073, 13623, 13230, 12859,
    12560, 12240, 11861, 11456, 11081, 10714, 10360, 10027,  9679,
    9368,  9056,  8680,  8331,  7995,  7668,  7376,  7084,  6823,
    6562,  6345,  6125,  5939,  5756,  5571,  5421,  5240,  5086,
    4976,  4829,  4719,  4616,  4463,  4393,  4280,  4166,  4092,
    3980,  3909,  3835,  3755,  3688,  3621,  3541,  3467,  3396,
    3323,  3247,  3170,  3096,  3021,  2952,  2874,  2804,  2727,
    2657,  2583,  2509,  2437,  2362,  2290,  2211,  2136,  2068,
    1996,  1915,  1858,  1773,  1692,  1620,  1552,  1477,  1398,
    1326,  1251,  1179,  1109,  1031,   961,   884,   814,   736,
    667,   592,   518,   441,   369,   292,   221,   151,    86,
    64,     0
};


// ----------------------------------------------------------
//   Error handling
// ----------------------------------------------------------

// Description: Error handling of libjpeg inside Imaging Framework
struct libjpegErrorMgr {
    struct jpeg_error_mgr pub;	/* "public" fields */

    jmp_buf setjmp_buffer;	/* for return to caller */
};
typedef struct libjpegErrorMgr * libjpegErrorMgrPtr;

void libjpegErrorExit(j_common_ptr cinfo)
{
    char szErrorMessage[JMSG_LENGTH_MAX];

    // cinfo->err really points to a libjpegErrorMgr struct, so coerce pointer
    libjpegErrorMgrPtr vErrorMgr = (libjpegErrorMgrPtr) cinfo->err;

    // Create message string
    (*cinfo->err->format_message) (cinfo, szErrorMessage);

    // Return control to the caller of JPEG library (setjmp point)
    longjmp(vErrorMgr->setjmp_buffer, 1);
}

// ----------------------------------------------------------
//   Main program
// ----------------------------------------------------------

// Description: algorythm that detects quality of a JPEG
unsigned char detectQuality(struct jpeg_decompress_struct *cinfo)
{
    unsigned char ucQuality = 0;        // Detected JPEG quality between 0...99
    unsigned int ulQuantValue = 0;      // Used quantization value in file
    unsigned int ulDctQuantSum = 0;     // Sum of coefficient quantizers for all tables
    unsigned int *pulHash = NULL;       // Pointer to appropriate quantization hash table
    unsigned int *ulSums = NULL;        // Pointer to appropriate quantization sums table

    // Sum up coefficient quantizers for all available quantization tables in the jpeg file
    for (unsigned int i=0; i < NUM_QUANT_TBLS; i++)
    {
        if (cinfo->quant_tbl_ptrs[i] != NULL)
        {
            for (unsigned int j=0; j < DCTSIZE2; j++)
            {
                ulDctQuantSum+=cinfo->quant_tbl_ptrs[i]->quantval[j];
            }
        }
    }

    // Check if we process a color or grayscale image
    // Remarks: Usually a JPEG file contains a quantization table for luminance divisors Y (table 0)
    //          and a quantization table for chrominance divisors Cb and Cr (table 1)
    if ((cinfo->quant_tbl_ptrs[0] != NULL) && (cinfo->quant_tbl_ptrs[1] != NULL))
    {
        // Color image

        // Set pointer to appropriate sums and hash tables
        pulHash = ulHashYCbCr;
        ulSums = ulSumsYCbCr;

        // Determine used quantization value in file
        ulQuantValue = (unsigned int)(cinfo->quant_tbl_ptrs[0]->quantval[2]+
            cinfo->quant_tbl_ptrs[0]->quantval[53]+
            cinfo->quant_tbl_ptrs[1]->quantval[0]+
            cinfo->quant_tbl_ptrs[1]->quantval[DCTSIZE2-1]);


    }
    else
    {
        // Grayscale image (no chrominance quantization table available)
        if (cinfo->quant_tbl_ptrs[0] != NULL)
        {
            // Set pointer to appropriate sums and hash tables
            pulHash = ulHashY;
            ulSums = ulSumsY;

            // Determine used quantization value in file
            ulQuantValue = (unsigned int)(cinfo->quant_tbl_ptrs[0]->quantval[2]+
                cinfo->quant_tbl_ptrs[0]->quantval[53]);
        }
    }

    // Walk through table to find closest matching quality
    bool bContinue = true;
    for (unsigned int i=0; i<100 && bContinue; i++)
    {
        if ((ulQuantValue > pulHash[i]) || (ulDctQuantSum > ulSums[i])) //lint !e613
        {
            bContinue = false;

            ucQuality = (unsigned char)i;

            //if ( (ulQuantValue==hash[i]) && (ulDctQuantSum==sums[i]) )
            //{
            //    printf("Successfully detected exact JPEG quality.");
            //}
            //else
            //{
            //    printf("Successfully approximated JPEG quality.");
            //}
        }
    }

    return ucQuality;
}

// Description: Detects the JPEG quality factor of the given JPEG compresse data
// Remarks    : The concept of JPEG quality detection is not part of the JPEG libary but can be unterstood
//            : by having a look on open source implementations on Gimp (jpeg-quality.c) or ImageMagick (jpeg.c)
// Input      : strFilePath            - path to the jpeg file
// Return     : uint8_t                - 0       - Quality could not be detected
//                                     - 1...100 - Exact or approximated JPEG encoding quality
unsigned char DLL_CALLCONV 
FreeImage_JPEGDetectQuality(const char *strFilePath) {
    FILE            *pFile  = NULL;              // Input JPEG file
    unsigned char   ucQuality = 0;

	try {
        struct jpeg_decompress_struct cinfo;		// JPEG decompression parameters
        struct libjpegErrorMgr jerr;		    	// JPEG error handler

        // Set up the normal JPEG error routines and override error_exit
        cinfo.err = jpeg_std_error(&jerr.pub);
        jerr.pub.error_exit = libjpegErrorExit;
        if (setjmp(jerr.setjmp_buffer))
        {
            jpeg_destroy_decompress(&cinfo);
            return 0;
        }

        // Open input file stream
        if ((pFile=fopen((const char*)strFilePath, "rb")) == NULL)
        {
            return NULL;
        }

        // Allocate and initialize JPEG decompression object 
        jpeg_create_decompress(&cinfo);
        jpeg_stdio_src(&cinfo, pFile);

        // Read file parameters
        (void) jpeg_read_header(&cinfo, TRUE);

        ucQuality  = detectQuality(&cinfo);
      
        // Release JPEG decompression object and close file
        jpeg_destroy_decompress(&cinfo);
        fclose(pFile);

	} catch(const char *text) {
        fclose(pFile);
		FreeImage_OutputMessageProc(FIF_JPEG, text);
		return FALSE;
	}

    return ucQuality;
}


// Description: Detects the JPEG quality factor of the given JPEG compresse data
// Remarks    : The concept of JPEG quality detection is not part of the JPEG libary but can be unterstood
//            : by having a look on open source implementations on Gimp (jpeg-quality.c) or ImageMagick (jpeg.c)
// Input      : strFilePath            - path to the jpeg file
// Return     : uint8_t                - 0       - Quality could not be detected
//                                     - 1...100 - Exact or approximated JPEG encoding quality
unsigned char DLL_CALLCONV 
FreeImage_JPEGDetectQualityU(const wchar_t *strFilePath) {
    unsigned char   ucQuality   = 0;
#ifdef _WIN32
    FILE            *pFile      = NULL;              // Input JPEG file

    try {
        struct jpeg_decompress_struct cinfo;		// JPEG decompression parameters
        struct libjpegErrorMgr jerr;		    	// JPEG error handler

        // Set up the normal JPEG error routines and override error_exit
        cinfo.err = jpeg_std_error(&jerr.pub);
        jerr.pub.error_exit = libjpegErrorExit;
        if (setjmp(jerr.setjmp_buffer)) {
            jpeg_destroy_decompress(&cinfo);
            return NULL;
        }

        // Open input file stream
        if ((pFile=_wfopen((const wchar_t*)strFilePath, L"rb")) == NULL)
        {
            return NULL;
        }

        // Allocate and initialize JPEG decompression object 
        jpeg_create_decompress(&cinfo);
        jpeg_stdio_src(&cinfo, pFile);

        // Read file parameters
        (void) jpeg_read_header(&cinfo, TRUE);

        ucQuality = detectQuality(&cinfo);

        // Release JPEG decompression object and close file
        jpeg_destroy_decompress(&cinfo);
        fclose(pFile);

    } catch(const char *text) {
        fclose(pFile);
        FreeImage_OutputMessageProc(FIF_JPEG, text);
        return FALSE;
    }
#endif
    return ucQuality;
}



