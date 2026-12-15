#include "Lr2BlendSprite.h"

#include "Lr2AnimationFrameState.h"
#include "Lr2TimelineFrameState.h"

#include <QSGDynamicTexture>
#include <QSGGeometry>
#include <QSGGeometryNode>
#include <QSGMaterial>
#include <QSGMaterialShader>
#include <QSGTexture>
#include <QSGTextureProvider>

#include <array>
#include <cstring>

namespace qml::lr2 {
namespace {

class Lr2BlendMaterial final : public QSGMaterial
{
  public:
    Lr2BlendMaterial() { setFlag(Blending); }

    QSGMaterialType* type() const override
    {
        static QSGMaterialType materialType;
        return &materialType;
    }

    QSGMaterialShader* createShader(
      QSGRendererInterface::RenderMode) const override;

    int compare(const QSGMaterial* otherMaterial) const override
    {
        const auto* other = static_cast<const Lr2BlendMaterial*>(otherMaterial);
        const auto compareValue = [](const auto& lhs, const auto& rhs) {
            return lhs < rhs ? -1 : (rhs < lhs ? 1 : 0);
        };

        if (const auto result = compareValue(blendMode, other->blendMode);
            result != 0) {
            return result;
        }
        if (texture == nullptr || other->texture == nullptr) {
            return compareValue(texture != nullptr, other->texture != nullptr);
        }
        if (const auto result = compareValue(texture->comparisonKey(),
                                             other->texture->comparisonKey());
            result != 0) {
            return result;
        }
        if (const auto result =
              compareValue(tint.rgba64(), other->tint.rgba64());
            result != 0) {
            return result;
        }
        if (const auto result =
              compareValue(transColor.rgba64(), other->transColor.rgba64());
            result != 0) {
            return result;
        }
        if (const auto result =
              compareValue(colorKeyEnabled, other->colorKeyEnabled);
            result != 0) {
            return result;
        }
        return compareValue(smooth, other->smooth);
    }

    QSGTexture* texture = nullptr;
    QColor tint = Qt::white;
    QColor transColor = Qt::black;
    bool colorKeyEnabled = false;
    bool smooth = true;
    int blendMode = 1;
};

class Lr2BlendShader final : public QSGMaterialShader
{
  public:
    Lr2BlendShader()
    {
        setShaderFileName(VertexStage,
                          QStringLiteral(":/Lr2/Lr2BlendSprite.vert.qsb"));
        setShaderFileName(FragmentStage,
                          QStringLiteral(":/Lr2/Lr2BlendSprite.frag.qsb"));
        setFlag(UpdatesGraphicsPipelineState);
    }

    bool updateUniformData(RenderState& state,
                           QSGMaterial* newMaterial,
                           QSGMaterial* oldMaterial) override
    {
        auto* buffer = state.uniformData();
        Q_ASSERT(buffer->size() >= 120);
        auto* material = static_cast<Lr2BlendMaterial*>(newMaterial);
        auto* old = static_cast<Lr2BlendMaterial*>(oldMaterial);
        bool changed = false;

        if (state.isMatrixDirty()) {
            const auto matrix = state.combinedMatrix();
            std::memcpy(buffer->data(), matrix.constData(), 64);
            changed = true;
        }
        if (state.isOpacityDirty()) {
            const float opacity = state.opacity();
            std::memcpy(buffer->data() + 64, &opacity, sizeof(opacity));
            changed = true;
        }

        const auto writeColor = [buffer](qsizetype offset,
                                         const QColor& color) {
            const std::array<float, 4> values{
                color.redF(), color.greenF(), color.blueF(), color.alphaF()
            };
            std::memcpy(buffer->data() + offset, values.data(), sizeof(values));
        };
        if (old == nullptr || material->tint != old->tint) {
            writeColor(80, material->tint);
            changed = true;
        }
        if (old == nullptr || material->transColor != old->transColor) {
            writeColor(96, material->transColor);
            changed = true;
        }
        if (old == nullptr ||
            material->colorKeyEnabled != old->colorKeyEnabled) {
            const float enabled = material->colorKeyEnabled ? 1.0F : 0.0F;
            std::memcpy(buffer->data() + 112, &enabled, sizeof(enabled));
            changed = true;
        }
        if (old == nullptr || material->blendMode != old->blendMode) {
            const float blendMode = static_cast<float>(material->blendMode);
            std::memcpy(buffer->data() + 116, &blendMode, sizeof(blendMode));
            changed = true;
        }
        return changed;
    }

    void updateSampledImage(RenderState& state,
                            int binding,
                            QSGTexture** texture,
                            QSGMaterial* newMaterial,
                            QSGMaterial*) override
    {
        if (binding != 1) {
            return;
        }
        auto* material = static_cast<Lr2BlendMaterial*>(newMaterial);
        *texture = material->texture;
        if (*texture != nullptr) {
            (*texture)->commitTextureOperations(state.rhi(),
                                                state.resourceUpdateBatch());
        }
    }

    bool updateGraphicsPipelineState(RenderState&,
                                     GraphicsPipelineState* pipeline,
                                     QSGMaterial* newMaterial,
                                     QSGMaterial*) override
    {
        const auto* material = static_cast<Lr2BlendMaterial*>(newMaterial);
        pipeline->blendEnable = true;
        pipeline->separateBlendFactors = true;
        pipeline->srcAlpha = GraphicsPipelineState::Zero;
        pipeline->dstAlpha = GraphicsPipelineState::One;
        pipeline->opAlpha = GraphicsPipelineState::BlendOp::Add;

        switch (material->blendMode) {
            case 2: // DX_BLENDMODE_ADD
                pipeline->srcColor = GraphicsPipelineState::SrcAlpha;
                pipeline->dstColor = GraphicsPipelineState::One;
                pipeline->opColor = GraphicsPipelineState::BlendOp::Add;
                break;
            case 3: // DX_BLENDMODE_SUB (implemented by DxLib as reverse
                    // subtract)
                pipeline->srcColor = GraphicsPipelineState::SrcAlpha;
                pipeline->dstColor = GraphicsPipelineState::One;
                pipeline->opColor =
                  GraphicsPipelineState::BlendOp::ReverseSubtract;
                break;
            case 4: // DX_BLENDMODE_MUL
                pipeline->srcColor = GraphicsPipelineState::Zero;
                pipeline->dstColor = GraphicsPipelineState::SrcColor;
                pipeline->opColor = GraphicsPipelineState::BlendOp::Add;
                break;
            case 5: // DX_BLENDMODE_SUB2, DxLib's additive helper pass
                pipeline->srcColor = GraphicsPipelineState::SrcAlpha;
                pipeline->dstColor = GraphicsPipelineState::One;
                pipeline->opColor = GraphicsPipelineState::BlendOp::Add;
                break;
            case 9: // DX_BLENDMODE_INVDESTCOLOR
                pipeline->srcColor = GraphicsPipelineState::OneMinusDstColor;
                pipeline->dstColor = GraphicsPipelineState::Zero;
                pipeline->opColor = GraphicsPipelineState::BlendOp::Add;
                break;
            default:
                pipeline->srcColor = GraphicsPipelineState::SrcAlpha;
                pipeline->dstColor = GraphicsPipelineState::OneMinusSrcAlpha;
                pipeline->opColor = GraphicsPipelineState::BlendOp::Add;
                break;
        }
        return true;
    }
};

QSGMaterialShader*
Lr2BlendMaterial::createShader(QSGRendererInterface::RenderMode) const
{
    return new Lr2BlendShader;
}

class Lr2BlendNode final
  : public QObject
  , public QSGNode
{
  public:
    explicit Lr2BlendNode(QSGTextureProvider* provider)
      : providerValue(provider)
    {
        setFlag(UsePreprocess, true);
        materialValue = new Lr2BlendMaterial;
        geometryNode.setMaterial(materialValue);
        geometryNode.setFlag(QSGNode::OwnsMaterial);
        geometryNode.setGeometry(
          new QSGGeometry(QSGGeometry::defaultAttributes_TexturedPoint2D(), 4));
        geometryNode.setFlag(QSGNode::OwnsGeometry);
        connect(
          providerValue.data(),
          &QSGTextureProvider::textureChanged,
          this,
          [this]() { geometryNode.markDirty(QSGNode::DirtyMaterial); },
          Qt::DirectConnection);
    }

    void setState(const QRectF& targetRect,
                  const QRectF& sourceRect,
                  const QColor& tint,
                  const QColor& transColor,
                  bool colorKeyEnabled,
                  bool smooth,
                  int blendMode)
    {
        if (targetRectValue != targetRect || sourceRectValue != sourceRect) {
            targetRectValue = targetRect;
            sourceRectValue = sourceRect;
            geometryDirty = true;
        }

        if (materialValue->tint != tint ||
            materialValue->transColor != transColor ||
            materialValue->colorKeyEnabled != colorKeyEnabled ||
            materialValue->smooth != smooth ||
            materialValue->blendMode != blendMode) {
            materialValue->tint = tint;
            materialValue->transColor = transColor;
            materialValue->colorKeyEnabled = colorKeyEnabled;
            materialValue->smooth = smooth;
            materialValue->blendMode = blendMode;
            geometryNode.markDirty(QSGNode::DirtyMaterial);
        }
    }

    void preprocess() override
    {
        auto* provider = providerValue.data();
        auto* texture = provider != nullptr ? provider->texture() : nullptr;
        if (auto* dynamicTexture = qobject_cast<QSGDynamicTexture*>(texture)) {
            dynamicTexture->updateTexture();
        }

        if (texture == nullptr) {
            if (geometryNode.parent() != nullptr) {
                removeChildNode(&geometryNode);
            }
            materialValue->texture = nullptr;
            return;
        }

        texture->setFiltering(materialValue->smooth ? QSGTexture::Linear
                                                    : QSGTexture::Nearest);
        texture->setMipmapFiltering(QSGTexture::None);
        texture->setHorizontalWrapMode(QSGTexture::ClampToEdge);
        texture->setVerticalWrapMode(QSGTexture::ClampToEdge);

        if (materialValue->texture != texture) {
            materialValue->texture = texture;
            geometryDirty = true;
            geometryNode.markDirty(QSGNode::DirtyMaterial);
        }
        if (geometryDirty) {
            const auto textureRect =
              texture->convertToNormalizedSourceRect(sourceRectValue);
            QSGGeometry::updateTexturedRectGeometry(
              geometryNode.geometry(), targetRectValue, textureRect);
            geometryNode.markDirty(QSGNode::DirtyGeometry);
            geometryDirty = false;
        }
        if (geometryNode.parent() == nullptr) {
            appendChildNode(&geometryNode);
        }
    }

  private:
    QPointer<QSGTextureProvider> providerValue;
    Lr2BlendMaterial* materialValue = nullptr;
    QSGGeometryNode geometryNode;
    QRectF targetRectValue;
    QRectF sourceRectValue;
    bool geometryDirty = true;
};

} // namespace

Lr2BlendSprite::Lr2BlendSprite(QQuickItem* parent)
  : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
}

QQuickItem*
Lr2BlendSprite::source() const
{
    return sourceValue;
}

void
Lr2BlendSprite::setSource(QQuickItem* source)
{
    if (sourceValue == source) {
        return;
    }
    sourceValue = source;
    sourceChangedValue = true;
    emit sourceChanged();
    update();
}

QRectF
Lr2BlendSprite::sourceRect() const
{
    return sourceRectValue;
}

void
Lr2BlendSprite::setSourceRect(const QRectF& sourceRect)
{
    if (sourceRectValue == sourceRect) {
        return;
    }
    sourceRectValue = sourceRect;
    emit sourceRectChanged();
    update();
}

QColor
Lr2BlendSprite::tint() const
{
    return tintValue;
}

void
Lr2BlendSprite::setTint(const QColor& tint)
{
    if (tintValue == tint) {
        return;
    }
    tintValue = tint;
    emit tintChanged();
    update();
}

QColor
Lr2BlendSprite::transColor() const
{
    return transColorValue;
}

void
Lr2BlendSprite::setTransColor(const QColor& transColor)
{
    if (transColorValue == transColor) {
        return;
    }
    transColorValue = transColor;
    emit transColorChanged();
    update();
}

bool
Lr2BlendSprite::colorKeyEnabled() const
{
    return colorKeyEnabledValue;
}

void
Lr2BlendSprite::setColorKeyEnabled(bool enabled)
{
    if (colorKeyEnabledValue == enabled) {
        return;
    }
    colorKeyEnabledValue = enabled;
    emit colorKeyEnabledChanged();
    update();
}

bool
Lr2BlendSprite::textureSmooth() const
{
    return smoothValue;
}

void
Lr2BlendSprite::setTextureSmooth(bool smooth)
{
    if (smoothValue == smooth) {
        return;
    }
    smoothValue = smooth;
    emit smoothChanged();
    update();
}

int
Lr2BlendSprite::blendMode() const
{
    return blendModeValue;
}

void
Lr2BlendSprite::setBlendMode(int blendMode)
{
    if (blendModeValue == blendMode) {
        return;
    }
    blendModeValue = blendMode;
    emit blendModeChanged();
    update();
}

bool
Lr2BlendSprite::supportedBlendMode() const
{
    return supportsBlendMode(blendModeValue);
}

bool
Lr2BlendSprite::supportsBlendMode(int blendMode)
{
    return blendMode == 2 || blendMode == 3 || blendMode == 4 ||
           blendMode == 5 || blendMode == 9;
}

QObject*
Lr2BlendSprite::animationFrameState() const
{
    return animationFrameStateValue;
}

void
Lr2BlendSprite::setAnimationFrameState(QObject* state)
{
    auto* typedState = qobject_cast<Lr2AnimationFrameState*>(state);
    if (animationFrameStateValue == typedState) {
        return;
    }
    if (animationFrameConnection != nullptr) {
        QObject::disconnect(animationFrameConnection);
    }
    animationFrameStateValue = typedState;
    if (animationFrameStateValue) {
        animationFrameConnection = QObject::connect(
          animationFrameStateValue,
          &Lr2AnimationFrameState::effectiveSourceClipRectChanged,
          this,
          &Lr2BlendSprite::updateSourceRectFromAnimationState);
        updateSourceRectFromAnimationState();
    } else {
        animationFrameConnection = {};
    }
    emit animationFrameStateChanged();
}

QObject*
Lr2BlendSprite::timelineFrameState() const
{
    return timelineFrameStateValue;
}

void
Lr2BlendSprite::setTimelineFrameState(QObject* state)
{
    auto* typedState = qobject_cast<Lr2TimelineFrameState*>(state);
    if (timelineFrameStateValue == typedState) {
        return;
    }
    if (timelineFrameConnection != nullptr) {
        QObject::disconnect(timelineFrameConnection);
    }
    timelineFrameStateValue = typedState;
    if (timelineFrameStateValue) {
        timelineFrameConnection =
          QObject::connect(timelineFrameStateValue,
                           &Lr2TimelineFrameState::colorChanged,
                           this,
                           &Lr2BlendSprite::updateTintFromTimelineState);
        updateTintFromTimelineState();
    } else {
        timelineFrameConnection = {};
    }
    emit timelineFrameStateChanged();
}

void
Lr2BlendSprite::updateSourceRectFromAnimationState()
{
    if (const auto* animation = animationFrameStateValue.data()) {
        setSourceRect(animation->effectiveSourceClipRect());
    }
}

void
Lr2BlendSprite::updateTintFromTimelineState()
{
    if (const auto* timeline = timelineFrameStateValue.data()) {
        setTint(timeline->tintColor());
    }
}

QSGNode*
Lr2BlendSprite::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*)
{
    auto* sourceItem = sourceValue.data();
    if (sourceItem == nullptr || !sourceItem->isTextureProvider() ||
        !supportsBlendMode(blendModeValue)) {
        delete oldNode;
        return nullptr;
    }

    auto* node = static_cast<Lr2BlendNode*>(oldNode);
    if (sourceChangedValue) {
        delete node;
        node = nullptr;
        sourceChangedValue = false;
    }
    if (node == nullptr) {
        node = new Lr2BlendNode(sourceItem->textureProvider());
    }
    node->setState(boundingRect(),
                   sourceRectValue,
                   tintValue,
                   transColorValue,
                   colorKeyEnabledValue,
                   smoothValue,
                   blendModeValue);
    return node;
}
} // namespace qml::lr2
