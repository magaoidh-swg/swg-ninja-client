// IffSource.cpp -- see IffSource.h.
#include "IffSource.h"
#include "TreeFile.h"
#include "UtilityDiag.h"

namespace
{
    class TreeFileProvider : public IffProvider
    {
    public:
        explicit TreeFileProvider(const TreeFile *t) : tree_(t) {}
        bool exists(const std::string &p) const override { return tree_->exists(p); }
        bool read(const std::string &p, std::vector<uint8_t> &out) const override { return tree_->open(p, out); }
    private:
        const TreeFile *tree_;
    };

    TreeFileProvider *s_treeProvider = nullptr;
    const IffProvider *s_provider = nullptr;
}

void IffSource::setTreeFile(const TreeFile *tree)
{
    delete s_treeProvider;
    s_treeProvider = tree ? new TreeFileProvider(tree) : nullptr;
    s_provider = s_treeProvider;
}

void IffSource::setProvider(const IffProvider *provider)
{
    delete s_treeProvider;
    s_treeProvider = nullptr;
    s_provider = provider;
}

bool IffSource::isAvailable() { return s_provider != nullptr; }

bool IffSource::exists(const std::string &path)
{
    return s_provider && s_provider->exists(path);
}

bool IffSource::open(const std::string &path, Iff &out, bool optional)
{
    std::vector<uint8_t> data;
    if (!s_provider || !s_provider->read(path, data))
    {
        if (!optional)
            UtilityDiag::fatal("Iff: could not open file [%s]", path.c_str());
        return false;
    }
    out.setData(std::move(data));
    return true;
}
