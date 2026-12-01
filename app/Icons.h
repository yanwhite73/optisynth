#pragma once
#include <JuceHeader.h>

// Request 184: vector icons for the header and transport. Buttons keep their text and behaviour;
// HeaderLook draws the icon named in the button's "icon" property beside (or instead of) the text.
namespace optiui {
class ModuleDiceButton final : public juce::TextButton {
public:
    std::function<void()> editSettings;
    void mouseDown(const juce::MouseEvent& event) override {
        editing=event.mods.isPopupMenu() && bool(editSettings);
        if(!editing)TextButton::mouseDown(event);
    }
    void mouseDrag(const juce::MouseEvent& event) override {
        if(!editing)TextButton::mouseDrag(event);
    }
    void mouseUp(const juce::MouseEvent& event) override {
        if(!editing){TextButton::mouseUp(event);return;}
        editing=false;
        if(getLocalBounds().contains(event.getPosition()) && editSettings)editSettings();
    }
private:
    bool editing=false;
};

enum class Icon { none, prev, next, browse, save, dice, gear, speaker, mute, play, stop, restart, flow, cables, minus, plus, fit, matrix, unlocked, locked, power, steps, drum };

inline juce::Path iconPath(Icon icon, juce::Rectangle<float> b, float& stroke, bool& filled) {
    using juce::Path;Path p;stroke=1.6f;filled=false;
    const float x=b.getX(),y=b.getY(),w=b.getWidth(),h=b.getHeight(),cx=b.getCentreX(),cy=b.getCentreY();
    switch(icon){
        case Icon::prev: p.startNewSubPath(x+w*.62f,y+h*.18f);p.lineTo(x+w*.3f,cy);p.lineTo(x+w*.62f,y+h*.82f);stroke=2.f;break;
        case Icon::next: p.startNewSubPath(x+w*.38f,y+h*.18f);p.lineTo(x+w*.7f,cy);p.lineTo(x+w*.38f,y+h*.82f);stroke=2.f;break;
        case Icon::browse:   // a list: three rows with bullets
            for(int i=0;i<3;++i){const float r=y+h*(.22f+.28f*float(i));p.addEllipse(x+w*.05f,r-1.4f,2.8f,2.8f);p.startNewSubPath(x+w*.32f,r);p.lineTo(x+w*.95f,r);}
            break;
        case Icon::save:     // arrow into a tray
            p.startNewSubPath(cx,y+h*.08f);p.lineTo(cx,y+h*.62f);p.startNewSubPath(cx-w*.22f,y+h*.42f);p.lineTo(cx,y+h*.64f);p.lineTo(cx+w*.22f,y+h*.42f);
            p.startNewSubPath(x+w*.08f,y+h*.62f);p.lineTo(x+w*.08f,y+h*.9f);p.lineTo(x+w*.92f,y+h*.9f);p.lineTo(x+w*.92f,y+h*.62f);break;
        case Icon::dice:
            p.addRoundedRectangle(b.reduced(w*.06f),w*.2f);
            break;
        case Icon::power:
            p.addCentredArc(cx,cy+h*.06f,w*.36f,h*.36f,0.f,.58f,juce::MathConstants<float>::twoPi-.58f,true);
            p.startNewSubPath(cx,y+h*.07f);p.lineTo(cx,y+h*.50f);break;
        case Icon::locked:
        case Icon::unlocked:
            p.addRoundedRectangle(x+w*.18f,y+h*.47f,w*.64f,h*.45f,w*.08f);
            p.startNewSubPath(x+w*.31f,y+h*.47f);
            p.lineTo(x+w*.31f,y+h*.31f);
            p.cubicTo(x+w*.31f,y+h*.02f,x+w*.72f,y+h*.02f,x+w*.72f,y+h*.31f);
            if(icon==Icon::locked)p.lineTo(x+w*.72f,y+h*.47f);
            break;
        case Icon::gear: {   // eight teeth around a hollow hub
            const float outer=w*.48f,inner=w*.36f;
            for(int i=0;i<16;++i){
                const float a0=juce::MathConstants<float>::twoPi*(float(i)-.5f)/16.f,a1=juce::MathConstants<float>::twoPi*(float(i)+.5f)/16.f;
                const float r=i%2?inner:outer;
                const auto q0=juce::Point<float>(cx+r*std::sin(a0),cy-r*std::cos(a0)),q1=juce::Point<float>(cx+r*std::sin(a1),cy-r*std::cos(a1));
                if(i==0)p.startNewSubPath(q0);else p.lineTo(q0);
                p.lineTo(q1);
            }
            p.closeSubPath();p.addEllipse(cx-w*.15f,cy-w*.15f,w*.3f,w*.3f);p.setUsingNonZeroWinding(false);filled=true;break;
        }
        case Icon::speaker: case Icon::mute:
            p.startNewSubPath(x+w*.08f,y+h*.38f);p.lineTo(x+w*.28f,y+h*.38f);p.lineTo(x+w*.52f,y+h*.14f);p.lineTo(x+w*.52f,y+h*.86f);p.lineTo(x+w*.28f,y+h*.62f);p.lineTo(x+w*.08f,y+h*.62f);p.closeSubPath();
            if(icon==Icon::speaker){p.addCentredArc(x+w*.52f,cy,w*.2f,h*.22f,0,.6f,2.55f,true);p.addCentredArc(x+w*.52f,cy,w*.38f,h*.38f,0,.6f,2.55f,true);}
            else{p.startNewSubPath(x+w*.66f,y+h*.34f);p.lineTo(x+w*.94f,y+h*.66f);p.startNewSubPath(x+w*.94f,y+h*.34f);p.lineTo(x+w*.66f,y+h*.66f);}
            break;
        case Icon::play: p.addTriangle(x+w*.2f,y+h*.12f,x+w*.2f,y+h*.88f,x+w*.88f,cy);filled=true;break;
        case Icon::stop: p.addRectangle(b.reduced(w*.18f));filled=true;break;
        case Icon::restart:  // circular arrow back to the start
            p.addCentredArc(cx,cy,w*.36f,h*.36f,0,-.9f,4.3f,true);
            p.startNewSubPath(cx-w*.36f-3.f,y+h*.18f);p.lineTo(cx-w*.32f,y+h*.34f);p.lineTo(cx-w*.12f,y+h*.22f);break;
        case Icon::flow:     // three connected nodes
            p.addEllipse(x,y+h*.1f,w*.28f,h*.28f);p.addEllipse(x,y+h*.62f,w*.28f,h*.28f);p.addEllipse(x+w*.72f,cy-h*.14f,w*.28f,h*.28f);
            p.startNewSubPath(x+w*.27f,y+h*.27f);p.lineTo(x+w*.73f,cy);p.startNewSubPath(x+w*.27f,y+h*.73f);p.lineTo(x+w*.73f,cy);break;
        case Icon::cables:
            p.startNewSubPath(x+w*.1f,y+h*.2f);p.cubicTo(x+w*.1f,y+h*.95f,x+w*.9f,y+h*.95f,x+w*.9f,y+h*.2f);
            p.addEllipse(x+w*.02f,y+h*.06f,w*.18f,h*.18f);p.addEllipse(x+w*.8f,y+h*.06f,w*.18f,h*.18f);break;
        case Icon::minus: p.startNewSubPath(x+w*.15f,cy);p.lineTo(x+w*.85f,cy);stroke=2.f;break;
        case Icon::plus: p.startNewSubPath(x+w*.15f,cy);p.lineTo(x+w*.85f,cy);p.startNewSubPath(cx,y+h*.15f);p.lineTo(cx,y+h*.85f);stroke=2.f;break;
        case Icon::fit:      // four corners pointing out
            for(auto [u,v]:std::initializer_list<std::pair<float,float>>{{0,0},{1,0},{0,1},{1,1}}){
                const float ex=x+w*u,ey=y+h*v,dx=u==0?1.f:-1.f,dy=v==0?1.f:-1.f;
                p.startNewSubPath(ex,ey+dy*h*.32f);p.lineTo(ex,ey);p.lineTo(ex+dx*w*.32f,ey);}
            break;
        case Icon::matrix:
            for(int i=0;i<3;++i)for(int j=0;j<3;++j)p.addRectangle(x+w*(.08f+.31f*float(i)),y+h*(.08f+.31f*float(j)),w*.22f,h*.22f);
            break;
        case Icon::steps:    // request 232: a row of steps, some lit
            for(int i=0;i<4;++i){const float sx=x+w*(.04f+.25f*float(i)),sh=h*(i%2?.34f:.62f);p.addRectangle(sx,y+h*.86f-sh,w*.17f,sh);}
            filled=true;break;
        case Icon::drum:     // request 232: a drum shell with a stick
            p.addEllipse(x+w*.06f,y+h*.34f,w*.88f,h*.26f);
            p.startNewSubPath(x+w*.06f,y+h*.47f);p.lineTo(x+w*.06f,y+h*.8f);
            p.startNewSubPath(x+w*.94f,y+h*.47f);p.lineTo(x+w*.94f,y+h*.8f);
            p.startNewSubPath(x+w*.06f,y+h*.8f);p.quadraticTo(cx,y+h*.98f,x+w*.94f,y+h*.8f);
            p.startNewSubPath(x+w*.32f,y+h*.06f);p.lineTo(x+w*.52f,y+h*.42f);
            break;
        case Icon::none: break;
    }
    return p;
}

struct HeaderLook final : juce::LookAndFeel_V4 {
    static HeaderLook& instance(){static HeaderLook look;return look;}
    static void set(juce::TextButton& b,Icon icon){b.getProperties().set("icon",int(icon));b.setLookAndFeel(&instance());}
    // Request 220: a power switch reads like one. Peach with a dark icon while the module is on;
    // a mid grey, lighter than the black card furniture, with a light icon while it is bypassed.
    static void moduleBypass(juce::TextButton& b,bool bypassed,const juce::String& name){
        set(b,Icon::power);b.setToggleState(!bypassed,juce::dontSendNotification);
        b.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xffdd947c));
        b.setColour(juce::TextButton::textColourOnId,juce::Colour(0xff171b1e));
        b.setColour(juce::TextButton::buttonColourId,juce::Colour(0xff6c7377));
        b.setColour(juce::TextButton::textColourOffId,juce::Colour(0xffe4e8ea));
        const auto action=(bypassed?"Enable ":"Bypass ")+name;
        b.setTitle(action);b.setTooltip(action);
    }
    static void moduleLock(juce::TextButton& b,bool locked,const juce::String& name){
        set(b,locked?Icon::locked:Icon::unlocked);
        b.setToggleState(locked,juce::dontSendNotification);
        b.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xffe0a458));
        b.setColour(juce::TextButton::textColourOnId,juce::Colour(0xff171b1e));
        const auto action=(locked?"Unlock ":"Lock ")+name+" for rolls";
        b.setTitle(action);b.setTooltip(action);
    }
    void drawButtonText(juce::Graphics& g,juce::TextButton& b,bool over,bool down) override {
        auto icon=Icon(int(b.getProperties().getWithDefault("icon",0)));
        // Transport buttons change their word with their state; the icon follows.
        if(icon==Icon::play&&b.getButtonText().startsWith("Stop"))icon=Icon::stop;
        if(icon==Icon::speaker&&b.getButtonText().startsWith("Stop"))icon=Icon::mute;
        const auto colour=b.findColour(b.getToggleState()?juce::TextButton::textColourOnId:juce::TextButton::textColourOffId)
                              .withMultipliedAlpha(b.isEnabled()?1.f:.5f);
        auto area=b.getLocalBounds().toFloat().reduced(8.f,4.f);
        const auto text=b.getButtonText();
        const float size=std::min(15.f,area.getHeight()-8.f);
        juce::Rectangle<float> box;
        if(text.isEmpty() && (icon==Icon::dice || icon==Icon::locked || icon==Icon::unlocked || icon==Icon::power)){
            const float side=std::min(16.f,float(std::min(b.getWidth(),b.getHeight())-4));
            box=b.getLocalBounds().toFloat().withSizeKeepingCentre(side,side);
        }else if(text.isEmpty())box=area.withSizeKeepingCentre(size,size);
        else{
            const auto font=getTextButtonFont(b,b.getHeight());
            const float textWidth=juce::GlyphArrangement::getStringWidth(font,text);
            const float total=(icon==Icon::none?0.f:size+7.f)+textWidth;
            float left=area.getCentreX()-total*.5f;
            if(icon!=Icon::none){box={left,area.getCentreY()-size*.5f,size,size};left+=size+7.f;}
            g.setFont(font);g.setColour(colour);
            g.drawText(text,juce::Rectangle<float>(left,area.getY(),textWidth+2.f,area.getHeight()),juce::Justification::centredLeft,false);
        }
        if(icon==Icon::none)return;
        float stroke;bool filled;
        const auto path=iconPath(icon,box,stroke,filled);
        g.setColour(colour.withMultipliedAlpha(over||down?1.f:.92f));
        if(filled)g.fillPath(path);
        else g.strokePath(path,juce::PathStrokeType(stroke,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
        if(icon==Icon::browse||icon==Icon::dice){   // bullets and pips read better filled
            juce::Path dots;
            if(icon==Icon::dice)for(auto [u,v]:std::initializer_list<std::pair<float,float>>{{.3f,.3f},{.7f,.3f},{.5f,.5f},{.3f,.7f},{.7f,.7f}})
                dots.addEllipse(box.getX()+box.getWidth()*u-1.5f,box.getY()+box.getHeight()*v-1.5f,3.f,3.f);
            else for(int i=0;i<3;++i)dots.addEllipse(box.getX()+box.getWidth()*.05f,box.getY()+box.getHeight()*(.22f+.28f*float(i))-1.4f,2.8f,2.8f);
            g.fillPath(dots);
        }
    }
};
}
