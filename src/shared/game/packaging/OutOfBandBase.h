// OutOfBandBase.h -- common base of the typed out-of-band attachments (OutOfBand<T>) that ride inside a chat/mail/system message string.
//
#ifndef SWG_SHARED_GAME_PACKAGING_OUTOFBANDBASE_H
#define SWG_SHARED_GAME_PACKAGING_OUTOFBANDBASE_H

class OutOfBandBase
{
public:
    virtual ~OutOfBandBase() = 0;

    int getPosition() const;
    unsigned char getTypeId() const;

protected:
    OutOfBandBase(char typeId, int position);

private:
    OutOfBandBase &operator=(const OutOfBandBase &rhs);
    OutOfBandBase(const OutOfBandBase &source);

    int           position;
    unsigned char typeId;
};

#endif
