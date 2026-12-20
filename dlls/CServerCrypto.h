#ifndef CSERVERCRYPTO_H
#define CSERVERCRYPTO_H

#include "ServerCryptData.h"
#include "../external/cryptopp/gcm.h"
#include "../external/cryptopp/aes.h"
#include "../external/cryptopp/sha.h"
#include "../external/cryptopp/osrng.h"

enum
{
	SERVER_CRYPTO_DIGEST_SIZE = 32,
	SERVER_CRYPTO_TAG_SIZE = 12
};

class CServerCrypto
{
public:
	bool Digest( unsigned char output[SERVER_CRYPTO_DIGEST_SIZE], const unsigned char *data, unsigned int length );
	bool Encrypt( servercryptdata_t &data, const unsigned char *plain, unsigned int length,
	              const unsigned char *key, unsigned int keyLength );
	bool Decrypt( const servercryptdata_t &data, unsigned char **plain,
	              const unsigned char *key, unsigned int keyLength );
	bool Recrypt( const servercryptdata_t &input, const unsigned char *keyIn, unsigned int keyInLength,
	              servercryptdata_t &output, const unsigned char *keyOut, unsigned int keyOutLength );
	bool ClearCryptData( servercryptdata_t &data );
	bool WriteCryptData( const servercryptdata_t &data );

private:
	CryptoPP::AutoSeededRandomPool            m_Random;
	CryptoPP::GCM<CryptoPP::AES>::Encryption  m_Encrypter;
	CryptoPP::GCM<CryptoPP::AES>::Decryption  m_Decrypter;
	CryptoPP::SHA256                          m_Digester;
};

#endif
