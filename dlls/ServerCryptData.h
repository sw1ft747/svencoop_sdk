#ifndef SERVERCRYPTDATA_H
#define SERVERCRYPTDATA_H

struct servercryptdata_t
{
	unsigned int   plainLength;
	unsigned char  *iv;
	unsigned int   ivLength;
	unsigned char  *encryptedData;
	unsigned int   encryptedDataLength;
	unsigned char  *encryptedDigest;

	void Clear();
};

#endif
