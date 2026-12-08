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

#ifndef _BARBER_POLE_H
#define _BARBER_POLE_H

#include <memory>

#include <beezer/BevelView.hpp>

// NewGUI port: the pole is a PNG (data/images/BarberPole.png, converted from the CMAP8 bitmap of
// Beezer.rdef with Haiku's system palette); it moves with the window's pulse as before.
class BarberPole : public BevelView
{
    public:
        BarberPole(gfx::Rect frame, const char* name);

        // Additional hooks
        void                SetValue(bool animate, bool adjustPulse = true);
        void                Animate();
        bool                IsAnimating() const;
        void                GetPreferredSize(float* width, float* height) override;
        void                AttachedToWindow() override;
        float               Width() const;

    private:
        // Private inherited hooks
        void                Draw(DrawContext& context) override;
        void                Pulse() override;

        // Data members
        std::shared_ptr<BBitmap> m_poleImage;
        float               m_imageWidth,
                            m_imageHeight,
                            m_edgeThickness,
                            m_y;
        bool                m_animate;

        typedef BevelView    _inherited;
};

#endif /* _BARBER_POLE_H */
