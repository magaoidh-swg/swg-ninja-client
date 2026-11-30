// CustomerServiceCategoryArchive.cpp -- see CustomerServiceCategoryArchive.h.
#include "CustomerServiceCategoryArchive.h"

void CustomerServiceCategoryArchive::put(Archive::ByteStream &target, const CustomerServiceCategory &category)
{
    Archive::put(target, category.m_categoryName);
    Archive::put(target, static_cast<uint32_t>(category.m_categoryId));
    Archive::put(target, static_cast<uint32_t>(category.m_subCategories.size()));
    for (std::vector<CustomerServiceCategory>::const_iterator i = category.m_subCategories.begin(); i != category.m_subCategories.end(); ++i)
        put(target, *i);
    Archive::put(target, static_cast<uint8_t>(category.m_isBugType ? 1 : 0));
    Archive::put(target, static_cast<uint8_t>(category.m_isServiceType ? 1 : 0));
}

void CustomerServiceCategoryArchive::get(Archive::ReadIterator &source, CustomerServiceCategory &category)
{
    Archive::get(source, category.m_categoryName);
    uint32_t id = 0;
    Archive::get(source, id);
    category.m_categoryId = id;

    // the sub category count is a SIGNED int (test eax, eax / jle; cmp ebx, eax / jl): a count >= 0x80000000 reads no sub category and the
    // flags follow directly
    int32_t count = 0;
    Archive::get(source, count);
    category.m_subCategories.clear();
    for (int32_t i = 0; i < count; ++i)
    {
        CustomerServiceCategory sub;
        get(source, sub);
        category.m_subCategories.push_back(sub);
    }

    uint8_t flag = 0;
    Archive::get(source, flag);
    category.m_isBugType = flag != 0;
    Archive::get(source, flag);
    category.m_isServiceType = flag != 0;
}

void CustomerServiceCategoryArchive::putList(Archive::ByteStream &target, const std::vector<CustomerServiceCategory> &list)
{
    Archive::put(target, static_cast<uint32_t>(list.size()));
    for (std::vector<CustomerServiceCategory>::const_iterator i = list.begin(); i != list.end(); ++i)
        put(target, *i);
}

void CustomerServiceCategoryArchive::getList(Archive::ReadIterator &source, std::vector<CustomerServiceCategory> &list)
{
    uint32_t count = 0;
    Archive::get(source, count);
    for (uint32_t i = 0; i < count; ++i)
    {
        CustomerServiceCategory category;
        get(source, category);
        list.push_back(category);
    }
}

bool CustomerServiceCategoryArchive::decodeList(const std::vector<uint8_t> &bytes, std::vector<CustomerServiceCategory> &list)
{
    list.clear();
    try
    {
        Archive::ReadIterator source(bytes.data(), bytes.size());
        // the original message unpack (AutoByteStream::unpack) reads its variables in turn and ignores whatever follows them: trailing bytes are not an error
        getList(source, list);
        return true;
    }
    catch (const Archive::ReadException &)
    {
        list.clear();
        return false;
    }
}
