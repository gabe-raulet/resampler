INCLUDES=-I/opt/homebrew/Cellar/portaudio/19.7.0/include -I/opt/homebrew/Cellar/portmidi/2.0.6/include -I/opt/homebrew/Cellar/libsndfile/1.2.2_1/include
LIBRARY=-L/opt/homebrew/Cellar/portaudio/19.7.0/lib -L/opt/homebrew/Cellar/portmidi/2.0.6/lib -L/opt/homebrew/Cellar/libsndfile/1.2.2_1/lib

all: resampler

resampler: resampler.c
	clang $(INCLUDES) $(LIBRARY) -lsndfile -o resampler resampler.c

clean:
	rm -rf *.dSYM *.o *.out resampler
