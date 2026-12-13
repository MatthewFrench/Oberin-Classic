#include "md5.h"

#ifdef __cplusplus
extern "C" {
#endif

static void MDPrint(mdContext)
MD5_CTX *mdContext;
{
    int i;

    for (i = 0; i < 16; i++)
        printf("%02x", mdContext->digest[i]);
}

#define TEST_BLOCK_SIZE 1000

#define TEST_BLOCKS 10000

static long TEST_BYTES = (long)TEST_BLOCK_SIZE * (long)TEST_BLOCKS;

static void MDTimeTrial()
{
    MD5_CTX mdContext;
    time_t endTime, startTime;
    unsigned char data[TEST_BLOCK_SIZE];
    unsigned int i;

    for (i = 0; i < TEST_BLOCK_SIZE; i++)
        data[i] = (unsigned char)(i & 0xFF);

    printf("MD5 time trial. Processing %ld characters...\n", TEST_BYTES);
    time(&startTime);

    MD5Init(&mdContext);
    for (i = TEST_BLOCKS; i > 0; i--)
        MD5Update(&mdContext, data, TEST_BLOCK_SIZE);
    MD5Final(&mdContext);

    time(&endTime);
    MDPrint(&mdContext);
    printf(" is digest of test input.\n");
    printf("Seconds to process test input: %ld\n", (long)(endTime - startTime));
    printf("Characters processed per second: %ld\n",
           TEST_BYTES / (endTime - startTime));
}

static void MDString(inString) char *inString;
{
    MD5_CTX mdContext;
    unsigned int len = strlen(inString);

    MD5Init(&mdContext);
    MD5Update(&mdContext, inString, len);
    MD5Final(&mdContext);
    MDPrint(&mdContext);
    printf(" \"%s\"\n\n", inString);
}

static void MDFile(filename) char *filename;
{
    FILE *inFile = fopen(filename, "rb");
    MD5_CTX mdContext;
    int bytes;
    unsigned char data[1024];

    if (inFile == NULL)
    {
        printf("%s can't be opened.\n", filename);
        return;
    }

    MD5Init(&mdContext);
    while ((bytes = fread(data, 1, 1024, inFile)) != 0)
        MD5Update(&mdContext, data, bytes);
    MD5Final(&mdContext);
    MDPrint(&mdContext);
    printf(" %s\n", filename);
    fclose(inFile);
}

static void MDFilter()
{
    MD5_CTX mdContext;
    int bytes;
    unsigned char data[16];

    MD5Init(&mdContext);
    while ((bytes = fread(data, 1, 16, stdin)) != 0)
        MD5Update(&mdContext, data, bytes);
    MD5Final(&mdContext);
    MDPrint(&mdContext);
    printf("\n");
}

static void MDTestSuite()
{
    printf("MD5 test suite results:\n\n");
    MDString("");
    MDString("a");
    MDString("abc");
    MDString("message digest");
    MDString("abcdefghijklmnopqrstuvwxyz");
    MDString("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789");
    MDString("1234567890123456789012345678901234567890\
1234567890123456789012345678901234567890");

    MDFile("foo");
}

void main(argc, argv) int argc;
char *argv[];
{
    int i;

    if (argc == 1)
        MDFilter();
    else
        for (i = 1; i < argc; i++)
            if (argv[i][0] == '-' && argv[i][1] == 's')
                MDString(argv[i] + 2);
            else if (strcmp(argv[i], "-t") == 0)
                MDTimeTrial();
            else if (strcmp(argv[i], "-x") == 0)
                MDTestSuite();
            else
                MDFile(argv[i]);
}

#ifdef __cplusplus
}
#endif
