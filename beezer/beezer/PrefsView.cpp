/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
 * Copyright (c) 2011, Chris Roberts
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * -> Redistributions of source code must retain the above copyright notice, this
 *    list of conditions and the following disclaimer.
 * -> Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 * -> Neither the name of the author nor the names of its contributors may
 *    be used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include <libngui/Button.hpp>
#include <libngui/CheckBox.hpp>
#include <libngui/Message.hpp>

#include <beezer/LangStrings.hpp>
#include <beezer/PrefsView.hpp>
#include <beezer/UIConstants.hpp>



PrefsView::PrefsView(gfx::Rect frame, const char* title, const char* description)
    : BevelView(frame, "", btInset, kFollowLeftTop, BViewFlag::WillDraw),
      m_revertBtn(NULL),
      m_titleStr(title),
      m_descriptionStr(description)
{
    // For use in inherited classes - to provide consistency among them we give these
    // member functions which they are supposed to use when needed
    m_margin = K_MARGIN + 2;
    m_vGap = 1;
    SetViewColor(K_BACKGROUND_COLOR);
    m_sectionFont = BFont::Bold();
}



PrefsView::~PrefsView()
{
}



const char* PrefsView::Description() const
{
    return m_descriptionStr.String();
}



const char* PrefsView::Title() const
{
    return m_titleStr.String();
}



bool PrefsView::IsChecked(BCheckBox* chkBox) const
{
    // Convert checkbox's value as a bool
    return chkBox->Value() == kControlOn;
}



void PrefsView::AddRevertButton()
{
    gfx::Rect bounds = Bounds();
    m_revertBtn = Add(std::make_unique<BButton>(gfx::Rect{bounds.x1 - m_margin - K_BUTTON_WIDTH,
                                                          bounds.y1 - m_margin - K_BUTTON_HEIGHT - 1,
                                                          bounds.x1 - m_margin, bounds.y1 - m_margin - 1},
                                                "PrefsView:defaultBtn", str(S_REVERT),
                                                std::make_unique<BMessage>(M_REVERT), kFollowLeftTop,
                                                BViewFlag::WillDraw | BViewFlag::Navigable));
}



void PrefsView::SetBitmap(SharedBitmap bmp)
{
    m_bitmap = std::move(bmp);
}



SharedBitmap PrefsView::Bitmap() const
{
    return m_bitmap;
}



void PrefsView::Render()
{
    // Derived class will override this, deliberately not made abstract
}



void PrefsView::Save()
{
    // Derived class will override this, deliberately not made abstract
}



void PrefsView::Load()
{
    // Derived class will override this, deliberately not made abstract
}
