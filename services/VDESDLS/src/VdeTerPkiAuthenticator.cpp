#include "VdeTerPkiAuthenticator.h"
#include <stdexcept>

namespace JNVDES100A::VDES
{
VdeTerPkiAuthenticator::VdeTerPkiAuthenticator(CertificateLookup lookup, SignatureVerifier verifier)
    : _lookup(std::move(lookup)), _verifier(std::move(verifier))
{
    if (!_lookup || !_verifier)
        throw std::invalid_argument("VDE-TER PKI callbacks must be configured");
}

bool VdeTerPkiAuthenticator::verify(
    const std::vector<std::uint8_t>& authenticatedBytes,
    const std::array<std::uint8_t, 6>& certificateFingerprint,
    const std::array<std::uint8_t, 64>& authenticationSequence) const
{
    auto certificate = _lookup(certificateFingerprint);
    return certificate && !certificate->empty() &&
           _verifier(*certificate, authenticatedBytes, authenticationSequence);
}
} // namespace JNVDES100A::VDES
