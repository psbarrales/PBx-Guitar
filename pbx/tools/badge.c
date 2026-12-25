/* Compile the user's existing PNG logo as a boot resource. The official
 * SDK accepts only a 144x28 GIF89a, maximum duration 3.92 s. Keep aspect
 * ratio, center the source mark on the black boot canvas and use its alpha
 * coverage as the monochrome ink. No redrawing and no external assets. */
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
    assert(argc==3);
    CFURLRef src=url(argv[1]), dst=url(argv[2]);
    CGImageSourceRef source=CGImageSourceCreateWithURL(src,NULL);
    assert(source && CGImageSourceGetCount(source)==1);
    CGImageRef mark=CGImageSourceCreateImageAtIndex(source,0,NULL);
    assert(mark && CGImageGetWidth(mark)==1024 && CGImageGetHeight(mark)==1536);
    CGColorSpaceRef color=CGColorSpaceCreateDeviceRGB();
    const int w=144,h=28;
    uint8_t *logo=calloc(1,1024*1536*4), *canvas=calloc(1,w*h*4);
    assert(canvas && logo);
    CGContextRef in=CGBitmapContextCreate(logo,1024,1536,8,4096,color,kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big);
    CGContextDrawImage(in,CGRectMake(0,0,1024,1536),mark);
    /* The original is a black mark on an almost transparent field. Ignore
     * the source's blank outer margins. Source box includes the tagline. */
    int x0=168,y0=456,srcw=802,srch=484;
    int ww=(srcw*h+srch/2)/srch;
    for (int y=0;y<h;++y) for(int x=0;x<w;++x) {
        uint32_t a=0,n=0;
        int col=x-(w-ww)/2;
        if (col>=0 && col<ww) {
            for (int v=y*srch/h;v<(y+1)*srch/h;++v)
                for (int k=col*srcw/ww;k<(col+1)*srcw/ww;++k) {
                    const uint8_t *p=logo+4*((v+y0)*1024+x0+k);
                    a+=p[3]; n++;
                }
        }
        uint8_t *p=canvas+4*(y*w+x);
        uint32_t l=n ? (a+n/2)/n : 0;
        p[0]=p[1]=p[2]=(uint8_t)l;
        p[3]=255;
    }
    CGContextRef ctx=CGBitmapContextCreate(canvas,w,h,8,w*4,color,kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big);
    CGImageRef frame=CGBitmapContextCreateImage(ctx);
    CGImageDestinationRef out=CGImageDestinationCreateWithURL(dst,CFSTR("com.compuserve.gif"),1,NULL);
    assert(out && frame);
    double t=3.9;
    CFNumberRef delay=CFNumberCreate(NULL,kCFNumberDoubleType,&t);
    const void *fk[]={kCGImagePropertyGIFDelayTime},*fv[]={delay};
    CFDictionaryRef gif=CFDictionaryCreate(NULL,fk,fv,1,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
    const void *pk[]={kCGImagePropertyGIFDictionary},*pv[]={gif};
    CFDictionaryRef attrs=CFDictionaryCreate(NULL,pk,pv,1,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
    CGImageDestinationAddImage(out,frame,attrs);
    assert(CGImageDestinationFinalize(out));
    CFRelease(attrs); CFRelease(gif); CFRelease(delay); CFRelease(out);
    CGImageRelease(frame); CGContextRelease(ctx); CGContextRelease(in);
    CGImageRelease(mark); CGColorSpaceRelease(color); CFRelease(source);
    CFRelease(src); CFRelease(dst); free(logo); free(canvas);
    /* ImageIO emits a Graphics Control Extension for a single frame on
     * this OS, yet still marks the stream 87a. Declare its actual 89a
     * grammar, after checking the encoded GCE and 390 cs delay. */
    FILE *f=fopen(argv[2],"r+b");
    unsigned char header[13], gce[9];
    assert(f && fread(header,1,13,f)==13 && (header[10]&0x80));
    assert(!memcmp(header,"GIF87a",6) || !memcmp(header,"GIF89a",6));
    assert(fseek(f,13+3*(2<<(header[10]&7)),SEEK_SET)==0 && fread(gce,1,9,f)==9);
    assert(gce[0]==0x21 && gce[1]==0xf9 && gce[2]==4 && gce[4]==134 && gce[5]==1 && !gce[7] && gce[8]==0x2c);
    rewind(f); assert(fwrite("GIF89a",1,6,f)==6 && fclose(f)==0);
    return 0;
}
