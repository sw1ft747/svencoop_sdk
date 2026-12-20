#include "extdll.h"
#include "enginecallback.h"
#include "CServerCrypto.h"
#include "../external/cryptopp/filters.h"
#include <stdexcept>
#include <string>

void CheckServerCryptData( const servercryptdata_t &data )
{
	if ( !data.plainLength )
		throw std::runtime_error( "Plain length is zero." );

	if ( !data.iv )
		throw std::runtime_error( "IV pointer is null." );

	if ( !data.ivLength )
		throw std::runtime_error( "IV length is zero." );

	if ( !data.encryptedData )
		throw std::runtime_error( "Encrypted data pointer is null." );

	if ( !data.encryptedDataLength )
		throw std::runtime_error( "Encrypted data length is zero." );

	if ( !data.encryptedDigest )
		throw std::runtime_error( "Encrypted digest pointer is null." );

	if ( data.encryptedDataLength <= SERVER_CRYPTO_TAG_SIZE || data.encryptedDataLength - SERVER_CRYPTO_TAG_SIZE != data.plainLength )
		throw std::runtime_error( "Decrypter integrity failed." );
}

bool CServerCrypto::Digest( unsigned char output[SERVER_CRYPTO_DIGEST_SIZE], const unsigned char *data, unsigned int length )
{
	m_Digester.CalculateDigest( output, data, length );
	return true;
}

void servercryptdata_t::Clear()
{
	delete[] iv;
	delete[] encryptedData;
	delete[] encryptedDigest;
	memset( this, 0, sizeof( *this ) );
}

bool CServerCrypto::ClearCryptData( servercryptdata_t &data )
{
	data.Clear();
	return true;
}

bool CServerCrypto::Encrypt( servercryptdata_t &data, const unsigned char *plain, unsigned int length,
                             const unsigned char *key, unsigned int keyLength )
{
	try
	{
		if ( !plain )
			throw std::runtime_error( "Plain data pointer is null." );

		if ( !length )
			throw std::runtime_error( "Plain data length is zero." );

		if ( !key )
			throw std::runtime_error( "Key pointer is null." );

		if ( !m_Encrypter.IsValidKeyLength( keyLength ) )
			throw std::runtime_error( "Key length invalid." );

		ClearCryptData( data );
		data.plainLength = length;
		data.ivLength = m_Encrypter.DefaultIVLength();
		data.iv = new unsigned char[data.ivLength];
		m_Random.GenerateBlock( data.iv, data.ivLength );
		m_Encrypter.SetKeyWithIV( key, keyLength, data.iv, data.ivLength );

		std::string encrypted;
		CryptoPP::AuthenticatedEncryptionFilter filter( m_Encrypter, new CryptoPP::StringSink( encrypted ), false, SERVER_CRYPTO_TAG_SIZE );

		filter.Put( plain, length );
		filter.MessageEnd();
		data.encryptedDataLength = (unsigned int) encrypted.size();
		data.encryptedData = new unsigned char[data.encryptedDataLength];
		memcpy( data.encryptedData, encrypted.data(), data.encryptedDataLength );
		data.encryptedDigest = new unsigned char[SERVER_CRYPTO_DIGEST_SIZE];
		Digest( data.encryptedDigest, data.encryptedData, data.encryptedDataLength );
		return true;
	}
	catch ( const CryptoPP::Exception &error )
	{
		ALERT( at_error, "Encrypt processing error: %s\n", error.what() );
	}
	catch ( const std::exception &error )
	{
		ALERT( at_error, "Encrypt error: %s\n", error.what() );
	}

	return false;
}

bool CServerCrypto::Decrypt( const servercryptdata_t &data, unsigned char **plain,
                             const unsigned char *key, unsigned int keyLength )
{
	if ( !plain )
		return false;

	try
	{
		CheckServerCryptData( data );

		if ( !key )
			throw std::runtime_error( "Key pointer is null." );

		if ( !m_Decrypter.IsValidKeyLength( keyLength ) )
			throw std::runtime_error( "Key length invalid." );

		m_Decrypter.SetKeyWithIV( key, keyLength, data.iv, data.ivLength );

		unsigned char digest[SERVER_CRYPTO_DIGEST_SIZE];

		Digest( digest, data.encryptedData, data.encryptedDataLength );

		if ( memcmp( digest, data.encryptedDigest, sizeof( digest ) ) )
			throw std::runtime_error( "Encrpyted digest mismatch." );

		std::string recovered;
		CryptoPP::AuthenticatedDecryptionFilter filter( m_Decrypter, new CryptoPP::StringSink( recovered ),
		    CryptoPP::AuthenticatedDecryptionFilter::THROW_EXCEPTION, SERVER_CRYPTO_TAG_SIZE );

		filter.Put( data.encryptedData, SERVER_CRYPTO_TAG_SIZE );
		filter.Put( data.encryptedData + SERVER_CRYPTO_TAG_SIZE, data.encryptedDataLength - SERVER_CRYPTO_TAG_SIZE );
		filter.MessageEnd();

		if ( !filter.GetLastResult() || recovered.size() != data.plainLength )
			throw std::runtime_error( "Decrypter integrity failed." );

		*plain = new unsigned char[data.plainLength];
		memcpy( *plain, recovered.data(), data.plainLength );
		return true;
	}
	catch ( const CryptoPP::Exception &error )
	{
		ALERT( at_error, "Decrypt processing error: %s\n", error.what() );
	}
	catch ( const std::exception &error )
	{
		ALERT( at_error, "Decrypt error: %s\n", error.what() );
	}

	return false;
}

bool CServerCrypto::Recrypt( const servercryptdata_t &input, const unsigned char *keyIn, unsigned int keyInLength,
                             servercryptdata_t &output, const unsigned char *keyOut, unsigned int keyOutLength )
{
	try
	{
		CheckServerCryptData( input );

		if ( !keyIn || !keyOut )
			throw std::runtime_error( "Key in pointer is null." );

		if ( !m_Decrypter.IsValidKeyLength( keyInLength ) || !m_Decrypter.IsValidKeyLength( keyOutLength ) )
			throw std::runtime_error( "Key in length invalid." );

		unsigned char *plain = NULL;

		if ( !Decrypt( input, &plain, keyIn, keyInLength ) )
			return false;

		bool result = Encrypt( output, plain, input.plainLength, keyOut, keyOutLength );

		delete[] plain;
		return result;
	}
	catch ( const std::exception &error )
	{
		ALERT( at_error, "Recrypt error: %s\n", error.what() );
	}

	return false;
}

bool CServerCrypto::WriteCryptData( const servercryptdata_t &data )
{
	if ( !data.plainLength && !data.ivLength && !data.encryptedDataLength && !data.encryptedDigest )
		return false;

	WRITE_LONG( data.plainLength );
	WRITE_LONG( data.ivLength );

	for ( unsigned int i = 0; data.iv && i < data.ivLength; i++ )
		WRITE_BYTE( data.iv[i] );

	WRITE_LONG( data.encryptedDataLength );

	for ( unsigned int i = 0; data.encryptedData && i < data.encryptedDataLength; i++ )
		WRITE_BYTE( data.encryptedData[i] );

	WRITE_LONG( data.encryptedDigest ? SERVER_CRYPTO_DIGEST_SIZE : 0 );

	for ( unsigned int i = 0; data.encryptedDigest && i < SERVER_CRYPTO_DIGEST_SIZE; i++ )
		WRITE_BYTE( data.encryptedDigest[i] );

	return true;
}
