// StlportSort.h -- the std::sort the original client was compiled with: STLport 4.x (SGI) introsort.
//
// Every std::sort instantiation of the original is this algorithm: an introsort loop with a 16-element threshold, depth limit
// 2 * floor(log2 n), median of three (first, middle, last - 1) and an unguarded partition; partial_sort (make_heap + pop_heap loop) when
// the depth limit runs out; a final insertion sort (guarded on the first 16 elements, unguarded after them).  Its users here are the
// InputMap command vectors, the AppearanceTemplate hardpoints and the WearableAppearanceMap entries.
// Why it is reproduced instead of calling std::sort: the sort is not stable, and the callers keep "the first of an equal run"
// (InputMap duplicate commands, hardpoint lookup by name, the wearable map's equal_range).  Which element of equal keys comes
// first depends on this exact algorithm; MSVC's std::sort orders ties differently.
//
// std::stable_sort (StlportSort::stableSort below) follows its instantiation for the ClientWorld collision results
// (vector<Object *>, CollisionObjectSorter; called once, from ClientWorld::internalCollideObjects):
//   stable_sort entry (temporary buffer + the top level of __inplace_stable_sort / __stable_sort_adaptive inlined)
//   __inplace_stable_sort (the insertion sort and the top level __merge_without_buffer inlined)
//   __stable_sort_adaptive (__merge_sort_with_buffer inlined)  __merge_sort_with_buffer (__chunk_insertion_sort and the first
//   __merge_sort_loop inlined)  __merge_without_buffer (lower_bound, upper_bound and rotate inlined)  __merge_adaptive
//   (__rotate_adaptive and __merge_backward inlined)  __insertion_sort  __linear_insert  upper_bound
//   lower_bound  rotate  __gcd  __merge_sort_loop  merge  copy
//   copy_backward  _Temporary_buffer accessors (size / begin); malloc, free.
// Why it is reproduced instead of calling std::stable_sort: the comparator of the original stores the first distance to a float and keeps the
// second at register precision, so two objects at the same distance can compare "less" both ways (and an object can compare less than itself).  Such a
// comparator is no strict weak order: MSVC's Debug STL aborts on it (_Debug_lt_pred, FAST_FAIL_INVALID_ARG), and the order it gives such pairs depends
// on the exact sequence of comparisons, which only this algorithm reproduces.  This code and the original were run on the same inputs,
// comparing the results and the complete sequence of comparator calls.
#ifndef SWG_SHARED_FOUNDATION_STLPORTSORT_H
#define SWG_SHARED_FOUNDATION_STLPORTSORT_H

#include <climits>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <type_traits>

namespace StlportSort
{
    template <class T, class Compare>
    inline const T &median(const T &a, const T &b, const T &c, Compare comp)
    {
        if (comp(a, b))
        {
            if (comp(b, c)) return b;
            if (comp(a, c)) return c;
            return a;
        }
        if (comp(a, c)) return a;
        if (comp(b, c)) return c;
        return b;
    }

    template <class T, class Compare>
    inline void pushHeap(T *first, ptrdiff_t holeIndex, ptrdiff_t topIndex, T value, Compare comp)
    {
        ptrdiff_t parent = (holeIndex - 1) / 2;
        while (holeIndex > topIndex && comp(first[parent], value))
        {
            first[holeIndex] = first[parent];
            holeIndex = parent;
            parent = (holeIndex - 1) / 2;
        }
        first[holeIndex] = value;
    }

    template <class T, class Compare>
    inline void adjustHeap(T *first, ptrdiff_t holeIndex, ptrdiff_t len, T value, Compare comp)
    {
        const ptrdiff_t topIndex = holeIndex;
        ptrdiff_t secondChild = 2 * holeIndex + 2;
        while (secondChild < len)
        {
            if (comp(first[secondChild], first[secondChild - 1]))
                --secondChild;
            first[holeIndex] = first[secondChild];
            holeIndex = secondChild;
            secondChild = 2 * (secondChild + 1);
        }
        if (secondChild == len)
        {
            first[holeIndex] = first[secondChild - 1];
            holeIndex = secondChild - 1;
        }
        pushHeap(first, holeIndex, topIndex, value, comp);
    }

    template <class T, class Compare>
    inline void makeHeap(T *first, T *last, Compare comp)
    {
        if (last - first < 2) return;
        const ptrdiff_t len = last - first;
        ptrdiff_t parent = (len - 2) / 2;
        for (;;)
        {
            adjustHeap(first, parent, len, first[parent], comp);
            if (parent == 0) return;
            --parent;
        }
    }

    template <class T, class Compare>
    inline void popHeap(T *first, T *last, Compare comp)
    {
        T value = last[-1];
        last[-1] = *first;
        adjustHeap(first, 0, last - 1 - first, value, comp);
    }

    // the pop_heap loop of partial_sort(first, last, last)
    template <class T, class Compare>
    inline void sortHeap(T *first, T *last, Compare comp)
    {
        for (T *i = last; i - first > 1; --i)
            popHeap(first, i, comp);
    }

    template <class T, class Compare>
    inline void unguardedLinearInsert(T *last, T value, Compare comp)
    {
        T *next = last - 1;
        while (comp(value, *next))
        {
            *last = *next;
            last = next;
            --next;
        }
        *last = value;
    }

    template <class T, class Compare>
    inline void insertionSort(T *first, T *last, Compare comp)
    {
        if (first == last) return;
        for (T *i = first + 1; i != last; ++i)
        {
            T value = *i;
            if (comp(value, *first))
            {
                for (T *p = i; p != first; --p)
                    *p = *(p - 1);
                *first = value;
            }
            else
                unguardedLinearInsert(i, value, comp);
        }
    }

    template <class T, class Compare>
    inline void unguardedInsertionSort(T *first, T *last, Compare comp)
    {
        for (T *i = first; i != last; ++i)
            unguardedLinearInsert(i, *i, comp);
    }

    template <class T, class Compare>
    inline T *unguardedPartition(T *first, T *last, T pivot, Compare comp)
    {
        for (;;)
        {
            while (comp(*first, pivot)) ++first;
            --last;
            while (comp(pivot, *last)) --last;
            if (!(first < last)) return first;
            T tmp = *first;
            *first = *last;
            *last = tmp;
            ++first;
        }
    }

    template <class T, class Compare>
    inline void introsortLoop(T *first, T *last, ptrdiff_t depthLimit, Compare comp)
    {
        while (last - first > 16)
        {
            if (depthLimit == 0)
            {
                makeHeap(first, last, comp);
                sortHeap(first, last, comp);
                return;
            }
            --depthLimit;
            T pivot = median(*first, *(first + (last - first) / 2), *(last - 1), comp);
            T *cut = unguardedPartition(first, last, pivot, comp);
            introsortLoop(cut, last, depthLimit, comp);
            last = cut;
        }
    }

    template <class T, class Compare>
    inline void finalInsertionSort(T *first, T *last, Compare comp)
    {
        if (last - first > 16)
        {
            insertionSort(first, first + 16, comp);
            unguardedInsertionSort(first + 16, last, comp);
        }
        else
            insertionSort(first, last, comp);
    }

    // std::sort(first, last, comp)
    template <class T, class Compare>
    inline void sort(T *first, T *last, Compare comp)
    {
        if (first == last) return;
        ptrdiff_t lg = 0;
        for (ptrdiff_t n = last - first; n != 1; n >>= 1)
            ++lg;
        introsortLoop(first, last, lg * 2, comp);
        finalInsertionSort(first, last, comp);
    }

    // ---- std::stable_sort (STLport 4.x / SGI), as the original instantiates it for a vector of pointers --------------------------------------------
    // The element type is trivially copyable in every instantiation of the original (the copies are memmove calls).

    // copy
    template <class T>
    inline T *copyForward(T *first, T *last, T *result)
    {
        static_assert(std::is_trivially_copyable<T>::value, "StlportSort: the stable sort moves elements with memmove");
        if (last == first)
            return result;
        std::memmove(result, first, static_cast<size_t>(last - first) * sizeof(T));
        return result + (last - first);
    }

    // copy_backward
    template <class T>
    inline T *copyBackward(T *first, T *last, T *result)
    {
        static_assert(std::is_trivially_copyable<T>::value, "StlportSort: the stable sort moves elements with memmove");
        const ptrdiff_t n = last - first;
        if (n > 0)
        {
            std::memmove(result - n, first, static_cast<size_t>(n) * sizeof(T));
            return result - n;
        }
        return result;
    }

    // __linear_insert: the guarded first test, then the unguarded insertion
    template <class T, class Compare>
    inline void linearInsert(T *first, T *last, T value, Compare comp)
    {
        if (comp(value, *first))
        {
            copyBackward(first, last, last + 1);
            *first = value;
        }
        else
            unguardedLinearInsert(last, value, comp);
    }

    // merge (also): an element of the second range goes first only when it is "less"
    template <class T, class Compare>
    inline T *merge(T *first1, T *last1, T *first2, T *last2, T *result, Compare comp)
    {
        while (first1 != last1 && first2 != last2)
        {
            if (comp(*first2, *first1))
            {
                *result = *first2;
                ++first2;
            }
            else
            {
                *result = *first1;
                ++first1;
            }
            ++result;
        }
        return copyForward(first2, last2, copyForward(first1, last1, result));
    }

    // __merge_backward
    template <class T, class Compare>
    inline T *mergeBackward(T *first1, T *last1, T *first2, T *last2, T *result, Compare comp)
    {
        if (first1 == last1)
            return copyBackward(first2, last2, result);
        if (first2 == last2)
            return copyBackward(first1, last1, result);
        --last1;
        --last2;
        for (;;)
        {
            if (comp(*last2, *last1))
            {
                *--result = *last1;
                if (first1 == last1)
                    return copyBackward(first2, ++last2, result);
                --last1;
            }
            else
            {
                *--result = *last2;
                if (first2 == last2)
                    return copyBackward(first1, ++last1, result);
                --last2;
            }
        }
    }

    // lower_bound (also)
    template <class T, class Compare>
    inline T *lowerBound(T *first, T *last, const T &value, Compare comp)
    {
        ptrdiff_t len = last - first;
        while (len > 0)
        {
            const ptrdiff_t half = len >> 1;
            T *const middle = first + half;
            if (comp(*middle, value))
            {
                first = middle + 1;
                len = len - half - 1;
            }
            else
                len = half;
        }
        return first;
    }

    // upper_bound (also)
    template <class T, class Compare>
    inline T *upperBound(T *first, T *last, const T &value, Compare comp)
    {
        ptrdiff_t len = last - first;
        while (len > 0)
        {
            const ptrdiff_t half = len >> 1;
            T *const middle = first + half;
            if (!comp(value, *middle))
            {
                first = middle + 1;
                len = len - half - 1;
            }
            else
                len = half;
        }
        return first;
    }

    // __gcd
    inline ptrdiff_t gcd(ptrdiff_t m, ptrdiff_t n)
    {
        while (n != 0)
        {
            const ptrdiff_t t = m % n;
            m = n;
            n = t;
        }
        return m;
    }

    // rotate for random access iterators (also): swap_ranges when both parts have the same length, else
    // the gcd cycles; returns first + (last - middle)
    template <class T>
    inline T *rotate(T *first, T *middle, T *last)
    {
        const ptrdiff_t n = last - first;
        const ptrdiff_t k = middle - first;
        const ptrdiff_t l = n - k;
        T *const result = first + (last - middle);
        if (k == 0)
            return last;
        if (k == l)
        {
            for (T *a = first, *b = middle; a != middle; ++a, ++b)
            {
                const T tmp = *a;
                *a = *b;
                *b = tmp;
            }
            return result;
        }
        const ptrdiff_t d = gcd(n, k);
        for (ptrdiff_t i = 0; i < d; ++i)
        {
            const T tmp = *first;
            T *p = first;
            if (k < l)
            {
                for (ptrdiff_t j = 0; j < l / d; ++j)
                {
                    if (p > first + l)
                    {
                        *p = *(p - l);
                        p -= l;
                    }
                    *p = *(p + k);
                    p += k;
                }
            }
            else
            {
                for (ptrdiff_t j = 0; j < k / d - 1; ++j)
                {
                    if (p < last - k)
                    {
                        *p = *(p + k);
                        p += k;
                    }
                    *p = *(p - l);
                    p -= l;
                }
            }
            *p = tmp;
            ++first;
        }
        return result;
    }

    // __merge_without_buffer
    template <class T, class Compare>
    inline void mergeWithoutBuffer(T *first, T *middle, T *last, ptrdiff_t len1, ptrdiff_t len2, Compare comp)
    {
        if (len1 == 0 || len2 == 0)
            return;
        if (len1 + len2 == 2)
        {
            if (comp(*middle, *first))
            {
                const T tmp = *first;
                *first = *middle;
                *middle = tmp;
            }
            return;
        }
        T *firstCut = first;
        T *secondCut = middle;
        ptrdiff_t len11 = 0;
        ptrdiff_t len22 = 0;
        if (len1 > len2)
        {
            len11 = len1 / 2;
            firstCut = first + len11;
            secondCut = lowerBound(middle, last, *firstCut, comp);
            len22 = secondCut - middle;
        }
        else
        {
            len22 = len2 / 2;
            secondCut = middle + len22;
            firstCut = upperBound(first, middle, *secondCut, comp);
            len11 = firstCut - first;
        }
        T *const newMiddle = rotate(firstCut, middle, secondCut);
        mergeWithoutBuffer(first, firstCut, newMiddle, len11, len22, comp);
        mergeWithoutBuffer(newMiddle, secondCut, last, len1 - len11, len2 - len22, comp);
    }

    // __inplace_stable_sort (the sort without a temporary buffer)
    template <class T, class Compare>
    inline void inplaceStableSort(T *first, T *last, Compare comp)
    {
        if (last - first < 15)
        {
            insertionSort(first, last, comp);
            return;
        }
        T *const middle = first + (last - first) / 2;
        inplaceStableSort(first, middle, comp);
        inplaceStableSort(middle, last, comp);
        mergeWithoutBuffer(first, middle, last, middle - first, last - middle, comp);
    }

    // __merge_sort_loop
    template <class T, class Compare>
    inline void mergeSortLoop(T *first, T *last, T *result, ptrdiff_t stepSize, Compare comp)
    {
        const ptrdiff_t twoStep = 2 * stepSize;
        while (last - first >= twoStep)
        {
            result = merge(first, first + stepSize, first + stepSize, first + twoStep, result, comp);
            first += twoStep;
        }
        // min(last - first, stepSize)
        if (last - first <= stepSize)
            stepSize = last - first;
        merge(first, first + stepSize, first + stepSize, last, result, comp);
    }

    const ptrdiff_t kStableSortChunkSize = 7;   // __stl_chunk_size

    // __chunk_insertion_sort (inlines the insertion sort as __linear_insert calls, the same comparisons)
    template <class T, class Compare>
    inline void chunkInsertionSort(T *first, T *last, ptrdiff_t chunkSize, Compare comp)
    {
        while (last - first >= chunkSize)
        {
            insertionSort(first, first + chunkSize, comp);
            first += chunkSize;
        }
        insertionSort(first, last, comp);
    }

    // __merge_sort_with_buffer
    template <class T, class Compare>
    inline void mergeSortWithBuffer(T *first, T *last, T *buffer, Compare comp)
    {
        const ptrdiff_t len = last - first;
        T *const bufferLast = buffer + len;
        ptrdiff_t stepSize = kStableSortChunkSize;
        chunkInsertionSort(first, last, stepSize, comp);
        while (stepSize < len)
        {
            mergeSortLoop(first, last, buffer, stepSize, comp);
            stepSize *= 2;
            mergeSortLoop(buffer, bufferLast, first, stepSize, comp);
            stepSize *= 2;
        }
    }

    // __rotate_adaptive
    template <class T>
    inline T *rotateAdaptive(T *first, T *middle, T *last, ptrdiff_t len1, ptrdiff_t len2, T *buffer, ptrdiff_t bufferSize)
    {
        if (len1 > len2 && len2 <= bufferSize)
        {
            T *const bufferEnd = copyForward(middle, last, buffer);
            copyBackward(first, middle, last);
            return copyForward(buffer, bufferEnd, first);
        }
        if (len1 <= bufferSize)
        {
            T *const bufferEnd = copyForward(first, middle, buffer);
            copyForward(middle, last, first);
            return copyBackward(buffer, bufferEnd, last);
        }
        return rotate(first, middle, last);
    }

    // __merge_adaptive
    template <class T, class Compare>
    inline void mergeAdaptive(T *first, T *middle, T *last, ptrdiff_t len1, ptrdiff_t len2, T *buffer, ptrdiff_t bufferSize, Compare comp)
    {
        if (len1 <= len2 && len1 <= bufferSize)
        {
            T *const bufferEnd = copyForward(first, middle, buffer);
            merge(buffer, bufferEnd, middle, last, first, comp);
        }
        else if (len2 <= bufferSize)
        {
            T *const bufferEnd = copyForward(middle, last, buffer);
            mergeBackward(first, middle, buffer, bufferEnd, last, comp);
        }
        else
        {
            T *firstCut = first;
            T *secondCut = middle;
            ptrdiff_t len11 = 0;
            ptrdiff_t len22 = 0;
            if (len1 > len2)
            {
                len11 = len1 / 2;
                firstCut = first + len11;
                secondCut = lowerBound(middle, last, *firstCut, comp);
                len22 = secondCut - middle;
            }
            else
            {
                len22 = len2 / 2;
                secondCut = middle + len22;
                firstCut = upperBound(first, middle, *secondCut, comp);
                len11 = firstCut - first;
            }
            T *const newMiddle = rotateAdaptive(firstCut, middle, secondCut, len1 - len11, len22, buffer, bufferSize);
            mergeAdaptive(first, firstCut, newMiddle, len11, len22, buffer, bufferSize, comp);
            mergeAdaptive(newMiddle, secondCut, last, len1 - len11, len2 - len22, buffer, bufferSize, comp);
        }
    }

    // __stable_sort_adaptive
    template <class T, class Compare>
    inline void stableSortAdaptive(T *first, T *last, T *buffer, ptrdiff_t bufferSize, Compare comp)
    {
        const ptrdiff_t len = (last - first + 1) / 2;
        T *const middle = first + len;
        if (len > bufferSize)
        {
            stableSortAdaptive(first, middle, buffer, bufferSize, comp);
            stableSortAdaptive(middle, last, buffer, bufferSize, comp);
        }
        else
        {
            mergeSortWithBuffer(first, middle, buffer, comp);
            mergeSortWithBuffer(middle, last, buffer, comp);
        }
        mergeAdaptive(first, middle, last, middle - first, last - middle, buffer, bufferSize, comp);
    }

    // The temporary buffer allocator: malloc / free of the C runtime.  A test passes its own to make allocations fail.
    struct MallocTemporaryBuffer
    {
        void *allocate(size_t bytes) const { return std::malloc(bytes); }
        void release(void *p) const { std::free(p); }
    };

    // std::stable_sort(first, last, comp).  get_temporary_buffer: at most INT_MAX / sizeof(T) elements, halved while malloc fails; without a
    // buffer the in-place merge sort runs.
    template <class T, class Compare, class Allocator>
    inline void stableSort(T *first, T *last, Compare comp, const Allocator &allocator)
    {
        const ptrdiff_t originalLength = last - first;
        const ptrdiff_t maxLength = static_cast<ptrdiff_t>(INT_MAX / sizeof(T));
        ptrdiff_t length = originalLength > maxLength ? maxLength : originalLength;
        T *buffer = nullptr;
        while (length > 0)
        {
            buffer = static_cast<T *>(allocator.allocate(static_cast<size_t>(length) * sizeof(T)));
            if (buffer)
                break;
            length /= 2;
        }
        if (!buffer)
            inplaceStableSort(first, last, comp);
        else
            stableSortAdaptive(first, last, buffer, length, comp);
        allocator.release(buffer);
    }

    template <class T, class Compare>
    inline void stableSort(T *first, T *last, Compare comp)
    {
        stableSort(first, last, comp, MallocTemporaryBuffer());
    }
}

#endif
