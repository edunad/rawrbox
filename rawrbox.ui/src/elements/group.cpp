#include <rawrbox/render/stencil.hpp>
#include <rawrbox/ui/elements/group.hpp>

namespace rawrbox {
	UIGroup::UIGroup(rawrbox::UIRoot* root) : rawrbox::UIContainer(root) {}

	// UTILS ----
	void UIGroup::setBorder(float border) { this->_border = border; }
	float UIGroup::getBorder() const { return this->_border; }

	void UIGroup::sizeToContents() {
		rawrbox::Vector2 totalSize = {0, 0};

		for (const std::shared_ptr<rawrbox::UIContainer>& child : this->getChildren()) {
			const rawrbox::Vector2f& pos = child->getPos();
			const rawrbox::Vector2f& size = child->getSize();

			if (totalSize.x < pos.x + size.x) totalSize.x = pos.x + size.x;
			if (totalSize.y < pos.y + size.y) totalSize.y = pos.y + size.y;
		}

		this->setSize(totalSize);
	}
	// ---------

	// DRAW ----
	void UIGroup::draw(rawrbox::Stencil& stencil) {
		if (this->_border <= 0.F) return;
		const rawrbox::Vector2f& size = this->getContentSize();

		stencil.pushOutline({this->_border, 0});
		stencil.drawBox({this->_border, this->_border}, size - this->_border * 2, rawrbox::Color::RGBAHex(0x0000001A));
		stencil.popOutline();
	}
	// -------
} // namespace rawrbox