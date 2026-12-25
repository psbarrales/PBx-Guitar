/* Host compiler for the approved PBx Guitars source. Keep the original
 * ink coverage and every line, including EST. 2026. Never sample a GIF.
 * The 800x480 crop scales uniformly by 7/40 in both axes. Integrate the
 * original 8-bit alpha over each output pixel using exact integer weights.
 * The LCD uses white ink on black and its native RGB565 byte order. */
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static CFURLRef url(const char *s) {
    return CFURLCreateFromFileSystemRepresentation(NULL,(const uint8_t *)s,strlen(s),false);
}
int main(int argc, char **argv) {
    assert(argc==2);
    CFURLRef src=url(argv[1]);
    CGImageSourceRef source=CGImageSourceCreateWithURL(src,NULL);
    assert(source && CGImageSourceGetCount(source)==1);
    CGImageRef mark=CGImageSourceCreateImageAtIndex(source,0,NULL);
    assert(mark && CGImageGetWidth(mark)==1024 && CGImageGetHeight(mark)==1536);
    CGColorSpaceRef color=CGColorSpaceCreateDeviceRGB();
    uint8_t *logo=calloc(1,1024*1536*4);
    assert(logo);
    CGContextRef in=CGBitmapContextCreate(logo,1024,1536,8,4096,color,kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big);
    assert(in);
    CGContextSetInterpolationQuality(in,kCGInterpolationNone);
    CGContextDrawImage(in,CGRectMake(0,0,1024,1536),mark);
    enum { X=170,Y=457,W=800,H=480, OUTW=140,OUTH=84 };
    _Static_assert(W*7==OUTW*40 && H*7==OUTH*40,"uniform crop and scale");
    int left=1024,top=1536,right=0,bottom=0;
    for(int y=0;y<1536;y++) for(int x=0;x<1024;x++) {
        if(logo[(y*1024+x)*4+3]<4) continue;
        if (x<left) left=x;
        if (x>right) right=x;
        if (y<top) top=y;
        if (y>bottom) bottom=y;
    }
    assert(left==175 && top==460 && right==965 && bottom==934);
    assert(left>=X && right<X+W && top>=Y && bottom<Y+H);
    for (int y=0;y<OUTH;y++) for (int x=0;x<OUTW;x++) {
        unsigned sum=0,area=0;
        int i0=x*40,i1=i0+40,j0=y*40,j1=j0+40;
        for(int j=j0/7;j*7<j1;j++) for(int i=i0/7;i*7<i1;i++) {
            int a=(i1<i*7+7?i1:i*7+7)-(i0>i*7?i0:i*7);
            int b=(j1<j*7+7?j1:j*7+7)-(j0>j*7?j0:j*7);
            assert(a>0 && b>0 && i<W && j<H);
            unsigned wt=(unsigned)(a*b);
            sum+=wt*logo[((j+Y)*1024+(i+X))*4+3];area+=wt;
        }
        assert(area==1600 && sum<=area*255);
        unsigned rb=(31u*sum+area*127u)/(area*255u);
        unsigned g=(63u*sum+area*127u)/(area*255u);
        unsigned rgb=(rb<<11)|(g<<5)|rb;
        assert(putchar(rgb>>8)!=EOF && putchar(rgb&255)!=EOF);
    }
    CGContextRelease(in);
    CGImageRelease(mark); CGColorSpaceRelease(color); CFRelease(source);
    CFRelease(src); free(logo);
    assert(fflush(stdout)==0);
    return 0;
}
