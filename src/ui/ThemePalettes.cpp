// SPDX-License-Identifier: GPL-3.0-or-later
#include "ThemeManager.h"
#include "ThemeSupport.h"

#include <QColor>
#include <QPalette>

using ThemeSupport::queryWindowsAccentColor;

// ---------------------------------------------------------------------------
// Palettes
// ---------------------------------------------------------------------------

QPalette ThemeManager::createWin11DarkPalette()
{
    QPalette p;
    const QColor window(0, 0, 0, 0);          // Transparent to reveal Windows 11 DWM Mica backdrop
    const QColor base(27, 27, 27);            // Fluent surface
    const QColor altBase(36, 36, 36);         // Fluent alternate item row
    const QColor button(45, 45, 45);          // Fluent control surface
    const QColor text(255, 255, 255);         // High-contrast primary text
    const QColor disabledText(141, 141, 141); // Fluent secondary text
    const QColor highlight = queryWindowsAccentColor(true);
    const QColor link(76, 194, 255);

    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, altBase);
    p.setColor(QPalette::ToolTipBase, QColor(44, 44, 44));
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::PlaceholderText, disabledText);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, button);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::BrightText, QColor(255, 153, 164));
    p.setColor(QPalette::Link, link);
    p.setColor(QPalette::Highlight, highlight);
    p.setColor(QPalette::HighlightedText, QColor(0, 0, 0));
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    p.setColor(QPalette::Accent, highlight);
#endif
    p.setColor(QPalette::Light, QColor(56, 56, 56));
    p.setColor(QPalette::Midlight, QColor(46, 46, 46));
    p.setColor(QPalette::Mid, QColor(40, 40, 40));
    p.setColor(QPalette::Dark, QColor(24, 24, 24));
    p.setColor(QPalette::Shadow, QColor(16, 16, 16));

    p.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
    p.setColor(QPalette::Disabled, QPalette::Text, disabledText);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);
    p.setColor(QPalette::Disabled, QPalette::Highlight, QColor(50, 50, 50));
    p.setColor(QPalette::Disabled, QPalette::HighlightedText, disabledText);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    p.setColor(QPalette::Disabled, QPalette::Accent, disabledText);
#endif

    return p;
}

QPalette ThemeManager::createWin11LightPalette()
{
    QPalette p;
    const QColor window(0, 0, 0, 0);          // Transparent to reveal Windows 11 DWM Mica backdrop
    const QColor base(255, 255, 255);         // Pure white surface
    const QColor altBase(249, 249, 249);      // Subtle alternate row
    const QColor button(251, 252, 253);       // Clean button surface
    const QColor text(27, 27, 27);            // Windows 11 primary text
    const QColor disabledText(141, 141, 141); // Secondary text
    const QColor highlight = queryWindowsAccentColor(false);
    const QColor link(0, 95, 184);

    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, altBase);
    p.setColor(QPalette::ToolTipBase, QColor(255, 255, 255));
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::PlaceholderText, disabledText);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, button);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::BrightText, Qt::red);
    p.setColor(QPalette::Link, link);
    p.setColor(QPalette::Highlight, highlight);
    p.setColor(QPalette::HighlightedText, Qt::white);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    p.setColor(QPalette::Accent, highlight);
#endif
    p.setColor(QPalette::Light, Qt::white);
    p.setColor(QPalette::Midlight, QColor(236, 236, 236));
    p.setColor(QPalette::Mid, QColor(209, 209, 209));
    p.setColor(QPalette::Dark, QColor(166, 166, 166));
    p.setColor(QPalette::Shadow, QColor(112, 112, 112));

    p.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
    p.setColor(QPalette::Disabled, QPalette::Text, disabledText);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);
    p.setColor(QPalette::Disabled, QPalette::Highlight, QColor(220, 220, 220));
    p.setColor(QPalette::Disabled, QPalette::HighlightedText, disabledText);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    p.setColor(QPalette::Disabled, QPalette::Accent, disabledText);
#endif

    return p;
}

QPalette ThemeManager::createWin10DarkPalette()
{
    QPalette p;
    const QColor window(25, 25, 25);
    const QColor base(32, 32, 32);
    const QColor altBase(40, 40, 40);
    const QColor button(45, 45, 45);
    const QColor text(255, 255, 255);
    const QColor disabledText(128, 128, 128);
    const QColor highlight = queryWindowsAccentColor(true);

    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, altBase);
    p.setColor(QPalette::ToolTipBase, QColor(40, 40, 40));
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::PlaceholderText, disabledText);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, button);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::Highlight, highlight);
    p.setColor(QPalette::HighlightedText, Qt::white);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    p.setColor(QPalette::Accent, highlight);
#endif
    p.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
    p.setColor(QPalette::Disabled, QPalette::Text, disabledText);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);
    return p;
}

QPalette ThemeManager::createWin10LightPalette()
{
    QPalette p;
    const QColor window(240, 240, 240);
    const QColor base(255, 255, 255);
    const QColor altBase(248, 248, 248);
    const QColor button(240, 240, 240);
    const QColor text(0, 0, 0);
    const QColor disabledText(140, 140, 140);
    const QColor highlight = queryWindowsAccentColor(false);

    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, altBase);
    p.setColor(QPalette::ToolTipBase, Qt::white);
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::PlaceholderText, disabledText);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, button);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::Highlight, highlight);
    p.setColor(QPalette::HighlightedText, Qt::white);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    p.setColor(QPalette::Accent, highlight);
#endif
    p.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
    p.setColor(QPalette::Disabled, QPalette::Text, disabledText);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);
    return p;
}

QPalette ThemeManager::createKdeDarkPalette()
{
    QPalette p;
    const QColor window(42, 46, 50);        // Breeze Dark background
    const QColor base(35, 38, 41);          // Breeze Dark view base
    const QColor altBase(29, 32, 35);
    const QColor button(49, 54, 59);        // Breeze Dark button
    const QColor text(239, 240, 241);       // Breeze Dark text
    const QColor disabledText(122, 126, 130);
    const QColor highlight(61, 174, 233);   // Breeze blue #3DAEE9

    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, altBase);
    p.setColor(QPalette::ToolTipBase, QColor(49, 54, 59));
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::PlaceholderText, disabledText);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, button);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::Highlight, highlight);
    p.setColor(QPalette::HighlightedText, Qt::white);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    p.setColor(QPalette::Accent, highlight);
#endif
    p.setColor(QPalette::Link, QColor(29, 153, 243));
    p.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
    p.setColor(QPalette::Disabled, QPalette::Text, disabledText);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);
    return p;
}

QPalette ThemeManager::createKdeLightPalette()
{
    QPalette p;
    const QColor window(239, 240, 241);     // Breeze Light background
    const QColor base(252, 252, 252);       // Breeze Light view base
    const QColor altBase(245, 245, 245);
    const QColor button(239, 240, 241);     // Breeze Light button
    const QColor text(49, 54, 59);          // Breeze Light text
    const QColor disabledText(149, 152, 155);
    const QColor highlight(61, 174, 233);   // Breeze blue #3DAEE9

    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, altBase);
    p.setColor(QPalette::ToolTipBase, Qt::white);
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::PlaceholderText, disabledText);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, button);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::Highlight, highlight);
    p.setColor(QPalette::HighlightedText, Qt::white);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    p.setColor(QPalette::Accent, highlight);
#endif
    p.setColor(QPalette::Link, QColor(41, 128, 185));
    p.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
    p.setColor(QPalette::Disabled, QPalette::Text, disabledText);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);
    return p;
}

QPalette ThemeManager::createFusionDarkPalette()
{
    QPalette p;
    const QColor window(53, 53, 53);          // Standard Fusion reference dark
    const QColor base(30, 30, 30);
    const QColor altBase(37, 37, 38);
    const QColor button(60, 60, 60);
    const QColor text(216, 216, 216);
    const QColor disabledText(122, 122, 122);
    const QColor highlight(42, 122, 222);     // Fusion clean blue
    const QColor link(77, 163, 255);

    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, altBase);
    p.setColor(QPalette::ToolTipBase, QColor(42, 42, 42));
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::PlaceholderText, disabledText);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, button);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::BrightText, QColor(255, 107, 107));
    p.setColor(QPalette::Link, link);
    p.setColor(QPalette::Highlight, highlight);
    p.setColor(QPalette::HighlightedText, Qt::white);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    p.setColor(QPalette::Accent, highlight);
#endif
    p.setColor(QPalette::Light, QColor(94, 94, 94));
    p.setColor(QPalette::Midlight, QColor(74, 74, 74));
    p.setColor(QPalette::Mid, QColor(56, 56, 56));
    p.setColor(QPalette::Dark, QColor(32, 32, 32));
    p.setColor(QPalette::Shadow, QColor(18, 18, 18));

    p.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
    p.setColor(QPalette::Disabled, QPalette::Text, disabledText);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);
    p.setColor(QPalette::Disabled, QPalette::Highlight, QColor(45, 50, 58));
    p.setColor(QPalette::Disabled, QPalette::HighlightedText, disabledText);

    return p;
}

QPalette ThemeManager::createFusionLightPalette()
{
    QPalette p;
    const QColor window(240, 240, 240);       // Standard Fusion reference light
    const QColor base(255, 255, 255);
    const QColor altBase(247, 247, 247);
    const QColor button(240, 240, 240);
    const QColor text(32, 32, 32);
    const QColor disabledText(140, 140, 140);
    const QColor highlight(48, 140, 198);     // Fusion light blue
    const QColor link(9, 105, 218);

    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, altBase);
    p.setColor(QPalette::ToolTipBase, QColor(255, 255, 220));
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::PlaceholderText, disabledText);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, button);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::BrightText, Qt::red);
    p.setColor(QPalette::Link, link);
    p.setColor(QPalette::Highlight, highlight);
    p.setColor(QPalette::HighlightedText, Qt::white);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    p.setColor(QPalette::Accent, highlight);
#endif
    p.setColor(QPalette::Light, Qt::white);
    p.setColor(QPalette::Midlight, QColor(228, 228, 228));
    p.setColor(QPalette::Mid, QColor(194, 194, 194));
    p.setColor(QPalette::Dark, QColor(158, 158, 158));
    p.setColor(QPalette::Shadow, QColor(116, 116, 116));

    p.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
    p.setColor(QPalette::Disabled, QPalette::Text, disabledText);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);
    p.setColor(QPalette::Disabled, QPalette::Highlight, QColor(208, 208, 208));
    p.setColor(QPalette::Disabled, QPalette::HighlightedText, disabledText);

    return p;
}
