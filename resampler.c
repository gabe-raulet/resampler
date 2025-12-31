#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <unistd.h>
#include <math.h>
#include <sndfile.h>

#ifndef TWOPI
#define TWOPI (6.283185307179586)
#endif

static double cutoff = 0.495;
static int kernel_size = 2000;

int read_input_wave_file(const char *fname, float **sig, int *chans, int *samps, int *rate);
int write_output_wave_file(const char *fname, const float *sig, int chans, int samps, int rate);
int resample(const float *insig, int chans, int inrate, int insamps, float **outsig, int *outsamps, int outrate);
int init_resampling_polyphase_filter(float **h, float ***hs, int L, int M, int K, double f);

int main(int argc, char *argv[])
{
    float *insig, *outsig;
    int insamps, outsamps;
    int inrate, outrate;
    int channels;
    int err;

    const char *infile = NULL;
    const char *outfile = NULL;

    outrate = 44100;

    int c;
    while ((c = getopt(argc, argv, "i:o:r:K:c:h")) >= 0)
    {
        if      (c == 'i') infile = optarg;
        else if (c == 'o') outfile = optarg;
        else if (c == 'r') outrate = atoi(optarg);
        else if (c == 'K') kernel_size = atoi(optarg);
        else if (c == 'c') cutoff = atof(optarg);
        else if (c == 'h')
        {
            fprintf(stderr, "Usage: %s [options] -i <input.wav> -o <output.wav>\n", argv[0]);
            fprintf(stderr, "Options: -r INT   new samplerate [%d]\n", outrate);
            fprintf(stderr, "         -K INT   sinc filter kernel size [%d]\n", kernel_size);
            fprintf(stderr, "         -c FLOAT filter cutoff [%.3f]\n", cutoff);
            fprintf(stderr, "         -h       help message\n");
            return 0;
        }
    }

    if (!infile) { fprintf(stderr, "error: missing -i <input.wav>\n");  return -1; }
    if (!outfile) { fprintf(stderr, "error: missing -o <output.wav>\n");  return -1; }

    if (kernel_size <= 0 || kernel_size % 2 != 0)
    {
        fprintf(stderr, "error: kernel size (-K %d) must be a positive even integer\n", kernel_size);
        return -1;
    }

    if (cutoff <= 0 || cutoff > 0.5)
    {
        fprintf(stderr, "error: filter cutoff (-c %.2f) must be in the interval (0, 0.5]\n", cutoff);
        return -1;
    }

    err = read_input_wave_file(infile, &insig, &channels, &insamps, &inrate);

    if (err < 0)
    {
        fprintf(stderr, "error: unable to read input file '%s'\n", infile);
        return -1;
    }

    err = resample(insig, channels, inrate, insamps, &outsig, &outsamps, outrate);

    if (err < 0)
    {
        fprintf(stderr, "error: something went wrong during resampling\n");
        return -1;
    }

    err = write_output_wave_file(outfile, outsig, channels, outsamps, outrate);

    if (err < 0)
    {
        fprintf(stderr, "error: unable to write output file '%s'\n", outfile);
        return -1;
    }

    free(outsig);
    free(insig);

    return 0;
}

int read_input_wave_file(const char *fname, float **sig, int *chans, int *samps, int *rate)
{
    if (!fname || !sig || !chans || !samps || !rate)
        return -1;

    SNDFILE *sf;
    SF_INFO info;

    sf = sf_open(fname, SFM_READ, &info);
    if (!sf) return -1;

    int frames = info.frames;
    int channels = info.channels;
    int samplerate = info.samplerate;

    float *buf = malloc(channels*frames*sizeof(float));

    if (!buf)
    {
        sf_close(sf);
        return -1;
    }

    sf_readf_float(sf, buf, frames);
    sf_close(sf);

    *sig = buf;
    *chans = channels;
    *samps = frames;
    *rate = samplerate;

    return 0;
}

int write_output_wave_file(const char *fname, const float *sig, int chans, int samps, int rate)
{
    if (!fname || !sig)
        return -1;

    SNDFILE *sf;
    SF_INFO info;

    info.channels = chans;
    info.samplerate = rate;
    info.format = SF_FORMAT_WAV | SF_FORMAT_PCM_16;

    sf = sf_open(fname, SFM_WRITE, &info);
    if (!sf) return -1;

    sf_writef_float(sf, sig, samps);
    sf_close(sf);

    return 0;
}

int gcd(int a, int b)
{
    int t;
    while (b != 0) { t = b; b = a % b; a = t; }
    return a;
}

void sample_factors(int inrate, int outrate, int *upsample, int *downsample)
{
    int d = gcd(inrate, outrate);
    *upsample = outrate/d;
    *downsample = inrate/d;
}

int resample(const float *insig, int chans, int inrate, int insamps, float **outsig, int *outsamps, int outrate)
{
    if (!insig || !outsig || !outsamps)
        return -1;

    int upsample; /* upsample factor */
    int downsample; /* downsample factor */

    sample_factors(inrate, outrate, &upsample, &downsample);

    int insize = insamps;
    int outsize = (insize*upsample + downsample - 1) / downsample;

    float *x;
    float *h;
    float **hs;
    float *y;

    x = (float *)insig;
    y = malloc(chans*outsize*sizeof(float));

    init_resampling_polyphase_filter(&h, &hs, upsample, downsample, kernel_size, cutoff);

    int outcount = outsize;
    int incount = 0;

    float *yptr = y;

    while (outcount > 0)
    {
        int m = incount < kernel_size? incount : kernel_size;
        int k = incount % upsample;
        int n = (m - k)/upsample;

        float *xi = x + chans*((incount - k)/upsample);
        float *hi = hs[k];

        for (int ch = 0; ch < chans; ++ch)
        {
            float *xchan = xi + ch;
            float *hchan = hi;

            double sample = 0.;

            for (int l = 0; l <= n; ++l)
            {
                sample += *xchan * *hchan;

                hchan++;
                xchan -= chans;
            }

            *yptr++ = sample;
        }

        incount += downsample;
        outcount--;
    }

    free(h);
    free(hs);

    *outsig = y;
    *outsamps = outsize;

    return 0;
}

double filter_coef(int i, double fc, int K)
{
    int D = K/2;

    if (i == D)
    {
        return TWOPI*fc;
    }
    else
    {
        return (sin(TWOPI*fc*(i-D))/(i-D)) * (0.42 - 0.5*cos((TWOPI*i)/K) + 0.08*cos((2*TWOPI*i)/K));
    }
}

int init_resampling_polyphase_filter(float **h, float ***hs, int L, int M, int K, double f)
{
    if (!h || !hs || L <= 0 || M <= 0 || K <= 0 || K % 2 != 0 || f <= 0 || f > 0.5)
        return -1;

    float *hp;
    float **hsp;

    hp = malloc((K+1)*sizeof(float));
    hsp = malloc(L*sizeof(float*));

    int D = K/2;
    double fc = f / (L > M? L : M);
    double sum = 0.;
    float *hptr = hp;

    for (int k = 0; k < L; ++k)
    {
        int n = (K-k)/L;
        hsp[k] = hptr;

        for (int l = 0; l <= n; ++l)
        {
            double coef = filter_coef(L*l + k, fc, K);

            sum += coef;
            *hptr++ = coef;
        }
    }

    sum /= L;

    for (int i = 0; i <= K; ++i)
        hp[i] /= sum;

    *h = hp;
    *hs = hsp;

    return 0;
}
