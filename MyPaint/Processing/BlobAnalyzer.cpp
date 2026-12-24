#include "pch.h"
#include "BlobAnalyzer.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace Processing
{
    namespace
    {
        class DisjointSet
        {
        public:
            DisjointSet()
            {
                // Label 0 is reserved for background.
                m_parent.push_back(0);
                m_rank.push_back(0u);
            }

            int MakeLabel()
            {
                const int label = static_cast<int>(m_parent.size());
                m_parent.push_back(label);
                m_rank.push_back(0u);
                return label;
            }

            int FindRoot(int x) noexcept
            {
                int root = x;
                while (m_parent[static_cast<std::size_t>(root)] != root)
                {
                    root = m_parent[static_cast<std::size_t>(root)];
                }

                while (m_parent[static_cast<std::size_t>(x)] != root)
                {
                    const int next = m_parent[static_cast<std::size_t>(x)];
                    m_parent[static_cast<std::size_t>(x)] = root;
                    x = next;
                }
                return root;
            }

            int Unite(int a, int b) noexcept
            {
                int ra = FindRoot(a);
                int rb = FindRoot(b);
                if (ra == rb)
                {
                    return ra;
                }

                if (m_rank[static_cast<std::size_t>(ra)] < m_rank[static_cast<std::size_t>(rb)])
                {
                    std::swap(ra, rb);
                }

                m_parent[static_cast<std::size_t>(rb)] = ra;
                if (m_rank[static_cast<std::size_t>(ra)] == m_rank[static_cast<std::size_t>(rb)])
                {
                    ++m_rank[static_cast<std::size_t>(ra)];
                }
                return ra;
            }

            void FlattenAll() noexcept
            {
                const std::size_t count = m_parent.size();
                for (std::size_t i = 1u; i < count; ++i)
                {
                    m_parent[i] = FindRoot(static_cast<int>(i));
                }
            }

            int RootOfFlattened(int label) const noexcept
            {
                return m_parent[static_cast<std::size_t>(label)];
            }

            std::size_t LabelCount() const noexcept
            {
                return m_parent.size();
            }

        private:
            std::vector<int> m_parent;
            std::vector<std::uint8_t> m_rank;
        };

        struct RawBlobStats
        {
            int minX = 0;
            int minY = 0;
            int maxX = 0;
            int maxY = 0;
            int area = 0;
            std::int64_t sumX = 0;
            std::int64_t sumY = 0;
        };
    }

    BlobAnalysisResult ExtractBlobs(
        const GrayImage& binaryMask,
        int minBlobArea,
        int maxBlobCount)
    {
        BlobAnalysisResult result{};
        if (!binaryMask.IsValid())
        {
            return result;
        }

        const int safeMinArea = (minBlobArea < 1) ? 1 : minBlobArea;
        const int safeMaxCount = (maxBlobCount < 1) ? 1 : maxBlobCount;

        const int width = binaryMask.width;
        const int height = binaryMask.height;
        const std::size_t totalPixels =
            static_cast<std::size_t>(width) * static_cast<std::size_t>(height);

        std::vector<int> labels(totalPixels, 0);
        DisjointSet dsu;

        // Pass 1: 8-connected provisional labeling & equivalence recording
        for (int y = 0; y < height; ++y)
        {
            const std::uint8_t* const maskRow = binaryMask.RowPtr(y);
            const std::size_t rowOffset =
                static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
            const std::size_t prevRowOffset = (y > 0)
                ? static_cast<std::size_t>(y - 1) * static_cast<std::size_t>(width)
                : 0u;

            for (int x = 0; x < width; ++x)
            {
                if (maskRow[x] == 0u)
                {
                    continue;
                }

                int neighborLabels[4] = { 0, 0, 0, 0 };
                int neighborCount = 0;

                if (y > 0)
                {
                    if (x > 0)
                    {
                        const int tl = labels[prevRowOffset + static_cast<std::size_t>(x - 1)];
                        if (tl > 0)
                        {
                            neighborLabels[neighborCount++] = tl;
                        }
                    }

                    const int top = labels[prevRowOffset + static_cast<std::size_t>(x)];
                    if (top > 0)
                    {
                        neighborLabels[neighborCount++] = top;
                    }

                    if (x + 1 < width)
                    {
                        const int tr = labels[prevRowOffset + static_cast<std::size_t>(x + 1)];
                        if (tr > 0)
                        {
                            neighborLabels[neighborCount++] = tr;
                        }
                    }
                }

                if (x > 0)
                {
                    const int left = labels[rowOffset + static_cast<std::size_t>(x - 1)];
                    if (left > 0)
                    {
                        neighborLabels[neighborCount++] = left;
                    }
                }

                const std::size_t currIdx = rowOffset + static_cast<std::size_t>(x);
                if (neighborCount == 0)
                {
                    labels[currIdx] = dsu.MakeLabel();
                }
                else
                {
                    int mergedRoot = dsu.FindRoot(neighborLabels[0]);
                    for (int i = 1; i < neighborCount; ++i)
                    {
                        mergedRoot = dsu.Unite(mergedRoot, neighborLabels[i]);
                    }
                    labels[currIdx] = mergedRoot;
                }
            }
        }

        if (dsu.LabelCount() <= 1u)
        {
            return result;
        }

        // Flatten equivalence table to compact component indices
        dsu.FlattenAll();
        std::vector<int> rootToComp(dsu.LabelCount(), -1);
        std::size_t compCount = 0u;
        for (std::size_t i = 1u; i < dsu.LabelCount(); ++i)
        {
            const std::size_t root = static_cast<std::size_t>(dsu.RootOfFlattened(static_cast<int>(i)));
            if (rootToComp[root] < 0)
            {
                rootToComp[root] = static_cast<int>(compCount++);
            }
        }

        std::vector<RawBlobStats> stats(compCount);

        // Pass 2: Accumulate area, bounding box, and centroid moments
        for (int y = 0; y < height; ++y)
        {
            const std::size_t rowOffset =
                static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
            for (int x = 0; x < width; ++x)
            {
                const int rawLabel = labels[rowOffset + static_cast<std::size_t>(x)];
                if (rawLabel == 0)
                {
                    continue;
                }

                const std::size_t root = static_cast<std::size_t>(dsu.RootOfFlattened(rawLabel));
                RawBlobStats& st = stats[static_cast<std::size_t>(rootToComp[root])];
                if (st.area == 0)
                {
                    st.minX = x;
                    st.maxX = x;
                    st.minY = y;
                    st.maxY = y;
                }
                else
                {
                    if (x < st.minX) { st.minX = x; }
                    if (x > st.maxX) { st.maxX = x; }
                    if (y < st.minY) { st.minY = y; }
                    if (y > st.maxY) { st.maxY = y; }
                }

                ++st.area;
                st.sumX += static_cast<std::int64_t>(x);
                st.sumY += static_cast<std::int64_t>(y);
            }
        }

        // Filter by minBlobArea
        result.blobs.reserve(compCount);
        for (const RawBlobStats& st : stats)
        {
            if (st.area < safeMinArea)
            {
                continue;
            }

            BlobFeature blob{};
            blob.x = st.minX;
            blob.y = st.minY;
            blob.width = st.maxX - st.minX + 1;
            blob.height = st.maxY - st.minY + 1;
            blob.area = st.area;
            blob.centroidX = static_cast<double>(st.sumX) / static_cast<double>(st.area);
            blob.centroidY = static_cast<double>(st.sumY) / static_cast<double>(st.area);
            result.blobs.push_back(blob);
        }

        // Sort by area descending (deterministic tie-break by y, then x)
        std::sort(
            result.blobs.begin(),
            result.blobs.end(),
            [](const BlobFeature& a, const BlobFeature& b) noexcept
            {
                if (a.area != b.area)
                {
                    return a.area > b.area;
                }
                if (a.y != b.y)
                {
                    return a.y < b.y;
                }
                return a.x < b.x;
            });

        // Enforce maxBlobCount safety cap after keeping largest blobs
        const std::size_t maxCountSz = static_cast<std::size_t>(safeMaxCount);
        if (result.blobs.size() > maxCountSz)
        {
            result.blobs.resize(maxCountSz);
            result.limitReached = true;
        }

        for (std::size_t i = 0u; i < result.blobs.size(); ++i)
        {
            result.blobs[i].id = static_cast<int>(i + 1u);
        }

        return result;
    }
}
