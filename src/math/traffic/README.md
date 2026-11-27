## Traffic observations and normalization

This module defines directed sensor metadata and raw and normalized traffic observations. `RateToCountNormalizer` validates that every raw observation matches the requested positive, fixed time bin, then converts its vehicle rate to a count distribution.

Rates are measured in vehicles per hour. The normalizer scales each rate by the bin length in hours; its current count uncertainty model assumes Poisson arrivals, so the count variance equals its mean.