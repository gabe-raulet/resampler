#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <unistd.h>
#include <math.h>
#include <sndfile.h>

int read_input_wave_file(const char *fname, float **sig, int *chans, int *samps, int *rate);
int write_output_wave_file(const char *fname, const float *sig, int chans, int samps, int rate);

int main(int argc, char *argv[])
{
    float *insig, *outsig;
    int insamps, outsamps;
    int inrate, outrate;
    int inchans, outchans;
    int err;

    const char *infile = NULL;
    const char *outfile = NULL;

    outrate = 44100;

    int c;
    while ((c = getopt(argc, argv, "i:o:r:h")) >= 0)
    {
        if      (c == 'i') infile = optarg;
        else if (c == 'o') outfile = optarg;
        else if (c == 'r') outrate = atoi(optarg);
        else if (c == 'h')
        {
            fprintf(stderr, "Usage: %s [options] -i <input.wav> -o <output.wav>\n", argv[0]);
            fprintf(stderr, "Options: -r INT new samplerate [%d]\n", outrate);
            fprintf(stderr, "         -h     help message\n");
            return 0;
        }
    }

    if (!infile) { fprintf(stderr, "error: missing -i <input.wav>\n");  return -1; }
    if (!outfile) { fprintf(stderr, "error: missing -o <output.wav>\n");  return -1; }

    err = read_input_wave_file(infile, &insig, &inchans, &insamps, &inrate);

    if (err < 0)
    {
        fprintf(stderr, "error: unable to read input file '%s'\n", infile);
        return -1;
    }

    err = write_output_wave_file(outfile, insig, inchans, insamps, outrate);

    if (err < 0)
    {
        fprintf(stderr, "error: unable to write output file '%s'\n", outfile);
        return -1;
    }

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
