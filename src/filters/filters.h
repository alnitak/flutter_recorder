#ifndef FILTERS_H
#define FILTERS_H

#include "../enums.h"
#include "../fast_mutex.h"
#include "generic_filter.h"

#include <vector>
#include <string>
#include <memory>
#include <map>

struct FilterObject
{
    RecorderFilterType type;
    std::unique_ptr<GenericFilter> filter;

    FilterObject(RecorderFilterType t, std::unique_ptr<GenericFilter> f)
        : type(t), filter(std::move(f)) {}

    bool operator==(RecorderFilterType const &i)
    {
        return (i == type);
    }
};

/// The filters applied to the captured audio, in the order they were added,
/// at most one of each type, and the parameters set for each type (kept when
/// the filter is removed, and given to it when it is added again).
class Filters
{
public:
    Filters(unsigned int samplerate);
    ~Filters();

    /// Makes the filters again for the format of the device, when it changed.
    /// A filter is made for one sample rate and one channel count, so that
    /// the audio thread only runs it.
    void setFormat(unsigned int samplerate, unsigned int channels);

    /// Return -1 if the filter is not active or its index
    int isFilterActive(RecorderFilterType filter);
    
    CaptureErrors addFilter(RecorderFilterType filterType);
    
    CaptureErrors removeFilter(RecorderFilterType filterType);
    
    std::vector<std::string> getFilterParamNames(RecorderFilterType filterType);
    
    /// Stores the value and gives it to the filter, if active. NaN and
    /// infinities change nothing.
    void setFilterParams(RecorderFilterType filterType, int attributeId, float value);
    
    /// The value of the active filter, or the stored one, or the default.
    float getFilterParams(RecorderFilterType filterType, int attributeId);
    
    void feedPlaybackData(const void *pData, ma_uint32 frameCount, unsigned int channels, ma_format format);

    unsigned int mSamplerate;
    unsigned int mChannels = 1;

    /// The audio thread runs these at every callback, with [mutex] held.
    /// The calls above come from one thread: it reads the list as it is, and
    /// takes [mutex] for the moment it adds, removes or replaces a filter.
    std::vector<std::unique_ptr<FilterObject>> filters;
    FastMutex mutex;
    std::map<RecorderFilterType, std::map<int, float>> mStoredParams;
};

#endif // FILTERS_H
