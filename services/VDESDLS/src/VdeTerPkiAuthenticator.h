#pragma once
#include "VdeTerBulletinCodec.h"
#include <functional>

namespace JNVDES100A::VDES
{
class VdeTerPkiAuthenticator final : public VdeTerBulletinCodec::Authenticator
{
  public:
    using Certificate = std::vector<std::uint8_t>;
    using CertificateLookup =
        std::function<std::optional<Certificate>(const std::array<std::uint8_t, 6>&)>;
    using SignatureVerifier = std::function<bool(
        const Certificate&, const std::vector<std::uint8_t>&, const std::array<std::uint8_t, 64>&)>;

    VdeTerPkiAuthenticator(CertificateLookup, SignatureVerifier);
    bool verify(const std::vector<std::uint8_t>&, const std::array<std::uint8_t, 6>&,
                const std::array<std::uint8_t, 64>&) const override;

  private:
    CertificateLookup _lookup;
    SignatureVerifier _verifier;
};
} // namespace JNVDES100A::VDES
