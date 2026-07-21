#include "VdeTerResourceController.h"
#include <stdexcept>

namespace JNVDES100A::VDES
{
VdeTerResourceController::VdeTerResourceController(VdeTerResourcePolicy policy) : _policy(policy)
{
    if (policy.requestTimeoutFrames == 0 || policy.inactivityTimeoutFrames == 0 ||
        policy.maximumRequestRetries == 0)
        throw std::invalid_argument("invalid VDE-TER resource policy");
}

bool VdeTerResourceController::begin(const VdeTerMessage& request, std::uint32_t currentFrame)
{
    if (request.type != VdeTerMessageType::ResourceRequest || request.originalSourceId == 0 ||
        request.nodeSourceId == 0 || request.priority != 0 ||
        (_status.state != VdeTerResourceState::Idle &&
         _status.state != VdeTerResourceState::Released &&
         _status.state != VdeTerResourceState::Delivered &&
         _status.state != VdeTerResourceState::Failed))
        return false;
    _request = request;
    _status = {};
    _status.state = VdeTerResourceState::Requesting;
    _deadlineFrame = currentFrame + _policy.requestTimeoutFrames;
    return true;
}

bool VdeTerResourceController::acceptAllocation(const VdeTerMessage& allocation,
                                                std::uint32_t currentFrame)
{
    if (!_request || allocation.type != VdeTerMessageType::ResourceAllocation ||
        allocation.destinationId != _request->originalSourceId ||
        (_status.state != VdeTerResourceState::Requesting &&
         _status.state != VdeTerResourceState::Allocated &&
         _status.state != VdeTerResourceState::Active))
        return false;
    if (allocation.logicalChannelTx == 255 && allocation.logicalChannelRx == 255)
    {
        _status.state = VdeTerResourceState::Released;
        return true;
    }
    if (allocation.logicalChannelTx == 255 || allocation.logicalChannelRx == 255 ||
        allocation.tdmaFrameDelay == 0)
        return false;
    _status.state = VdeTerResourceState::Allocated;
    _status.logicalChannelTx = allocation.logicalChannelTx;
    _status.logicalChannelRx = allocation.logicalChannelRx;
    _status.linkId = allocation.linkId;
    _status.sessionId = allocation.sessionId;
    _status.usableFromFrame = currentFrame + allocation.tdmaFrameDelay;
    _deadlineFrame = _status.usableFromFrame + _policy.inactivityTimeoutFrames;
    return true;
}

bool VdeTerResourceController::acceptAcknowledgement(const VdeTerMessage& acknowledgement,
                                                     std::uint32_t currentFrame)
{
    if (acknowledgement.type != VdeTerMessageType::Acknowledgement ||
        acknowledgement.sessionId != _status.sessionId ||
        (_status.state != VdeTerResourceState::Allocated &&
         _status.state != VdeTerResourceState::Active))
        return false;
    if (acknowledgement.adaptiveCodingOrEndDelivery == 3)
    {
        _status.state = VdeTerResourceState::Delivered;
        return true;
    }
    return noteActivity(currentFrame);
}

bool VdeTerResourceController::noteActivity(std::uint32_t currentFrame)
{
    if (_status.state != VdeTerResourceState::Allocated &&
        _status.state != VdeTerResourceState::Active)
        return false;
    if (currentFrame >= _status.usableFromFrame)
        _status.state = VdeTerResourceState::Active;
    _deadlineFrame = currentFrame + _policy.inactivityTimeoutFrames;
    return true;
}

std::vector<VdeTerMessage> VdeTerResourceController::advance(std::uint32_t currentFrame)
{
    std::vector<VdeTerMessage> controls;
    if (_status.state == VdeTerResourceState::Requesting && currentFrame >= _deadlineFrame)
    {
        if (_status.retries >= _policy.maximumRequestRetries)
            _status.state = VdeTerResourceState::Failed;
        else
        {
            ++_status.retries;
            _deadlineFrame = currentFrame + _policy.requestTimeoutFrames;
            controls.push_back(*_request);
        }
    }
    else if (_status.state == VdeTerResourceState::Allocated &&
             currentFrame >= _status.usableFromFrame)
        _status.state = VdeTerResourceState::Active;
    else if (_status.state == VdeTerResourceState::Active && currentFrame >= _deadlineFrame)
        _status.state = VdeTerResourceState::Failed;
    return controls;
}
} // namespace JNVDES100A::VDES
