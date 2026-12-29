#pragma once
void Settings::go(int p){
    navigating=true;metricList.clear();page=p;
    updates.clear();rows.Children().Clear();
    auto current=std::find(pages.begin(),pages.end(),p);
    if(current!=pages.end())nav.SelectedIndex(int(current-pages.begin()));
    find<ui::TextBlock>(L"Title").Text(titles[page]);
    show(find<Element>(L"PreviewPanel"),p>=Metrics&&p<=Appearance);
    show(find<Element>(L"LayoutLink"),p!=Layout);
    show(find<Element>(L"PreviewEdge"),p==Layout);
    if(p!=Layout)find<ui::ComboBox>(L"PreviewEdge").SelectedIndex(0);
    if(p<Metrics||p>Appearance)show(find<Element>(L"SidePreview"),false);
    theme();
    if(p==Metrics)metrics();
    else if(p==Home)home();
    else rest();
    update();
    find<ui::ScrollViewer>(L"Scroll").ChangeView(nullptr,box_value(0.).as<Windows::Foundation::IReference<double>>(),nullptr,true);
    navigating=false;
}
void Settings::metrics(){
    heading(L"Visible metrics",L"Drag to set priority");
    metricList.beginList(find<ui::ScrollViewer>(L"Scroll"));
    for(int i=0;i<Count;i++){
        int id=c.order[i];
        ui::StackPanel panel;
        auto g=columns({41,35,-1,0,38});
        g.Padding({0,3,6,3});g.MinHeight(46);
        ui::Border handle;handle.Background(ink(0,0));
        auto dots=label(L"⠿",16);dots.HorizontalAlignment(Horizontal::Center);dots.Opacity(.68);
        handle.Child(dots);accessible(handle,L"Drag to reorder "+wstring(names[id]));
        auto ico=glyph(metricIcons[id]);ico.HorizontalAlignment(Horizontal::Left);
        child(g,handle,0);child(g,ico,1);
        auto name=label(names[id]);name.TextWrapping(x::TextWrapping::Wrap);child(g,name,2);
        auto t=toggle(c.enabled[id]);accessible(t,names[id]);child(g,t,3);
        panel.Children().Append(g);
        auto details=columns({-1,0,0,0});
        details.Padding({42,8,14,8});details.Background(ink(0,19));show(details,id==Network);
        auto arrow=glyph(id==Network?0xE70E:0xE70D,12);
        ui::Button expand;expand.Content(arrow);expand.Background(ink(0,0));expand.BorderThickness({0,0,0,0});
        expand.HorizontalAlignment(Horizontal::Center);expand.VerticalAlignment(Vertical::Center);accessible(expand,L"Options for "+wstring(names[id]));
        expand.Click([details,arrow](auto&&,auto&&){
            bool open=details.Visibility()!=Visible::Visible;show(details,open);
            arrow.Glyph(open?L"\uE70E":L"\uE70D");
        });child(g,expand,4);
        if(id==Network){
            child(details,label(L"Speed unit",13),0);
            ui::ComboBox unit;
            for(auto text:{L"Bits per second (bps)",L"Bytes per second (B/s)"})unit.Items().Append(box_value(hstring(text)));
            unit.SelectedIndex(c.bytes?1:0);
            unit.SelectionChanged([this](Inspect const& sourceArg,auto&&){auto box=sourceArg.as<ui::ComboBox>();c.bytes=box.SelectedIndex()==1;save();});
            accessible(unit,L"Speed unit");child(details,unit,1);
        }else if(id==Disk){
            child(details,label(L"Drive",13),0);ui::ComboBox drive;
            std::vector<int> drives;
            for(int n=0;n<26;++n){
                wstring path=wstring(1,wchar_t('A'+n))+L":\\";
                if(GetDriveTypeW(path.c_str())!=DRIVE_FIXED)continue;
                drives.push_back(n);drive.Items().Append(box_value(path));
                if(n==c.drive)drive.SelectedIndex(int(drives.size()-1));
            }
            drive.SelectionChanged([this,drives](Inspect const& sourceArg,auto&&){auto box=sourceArg.as<ui::ComboBox>();
                if(box.SelectedIndex()>=0){c.drive=drives[box.SelectedIndex()];save();}
            });
            accessible(drive,L"Drive");child(details,drive,1);
        }else{
            auto value=label(L"",13);child(details,value,0);
            updates.push_back([this,value,id]{
                auto g=reading(id,c,s);
                if(id==Ram){value.Text(L"RAM "+g.a.value+L"   ·   "+memoryUsage(s));return;}
                value.Text(g.a.label+L" "+g.a.value+(g.b.value.empty()?L"":L"   ·   "+g.b.label+L" "+g.b.value));
            });
            if(id==CpuTemp||id==GpuTemp)child(details,button(L"Sensors",[this]{go(Sensors);}),1);
        }
        auto& row=metricList.cards[id];
        for(int d:{-1,1}){
            auto move=button(d<0?L"↑":L"↓",[this,id,d]{metricList.step(id,d);});
            move.Margin({6,0,0,0});
            accessible(move,d<0?L"Move up":L"Move down");
            child(details,move,d<0?2:3);
            (d<0?row.up:row.down)=move;
        }
        panel.Children().Append(details);
        row.box=card(panel);row.box.Margin({0,2,0,2});accessible(row.box,names[id]);
        metricList.attach(id,handle);
    }
    metricList.layout();
    rows.Children().Append(metricList.grid);
}
void Settings::home(){
    auto state=label(L"",14,600);
    updates.push_back([this,state]{
        state.Text(s.paused?L"Monitoring paused":s.stamp?L"Monitoring active":L"Waiting for readings");
    });
    row(0xe9d9,L"TaskMeter",state);
    heading(L"Performance",L"Recent readings");
    for(int kind:{Cpu,Gpu,Ram}){
        auto area=columns({145,-1,90});area.Padding({16,9,16,9});
        if(kind==Ram){
            ui::StackPanel title;title.VerticalAlignment(Vertical::Center);
            title.Children().Append(label(names[kind]));
            auto used=label(L"",12);used.Opacity(.78);title.Children().Append(used);
            updates.push_back([this,used]{used.Text(memoryUsage(s));});
            child(area,title,0);
        }else child(area,label(names[kind]),0);
        auto line=x::Shapes::Polyline{};line.Stroke(ink(kind==Cpu?0x46a9f7:kind==Gpu?0x29c7ad:0xab8cfe));line.StrokeThickness(1.8);
        ui::Canvas chart;chart.Height(48);chart.Children().Append(line);
        child(area,chart,1);
        auto value=label(L"",16,600);value.HorizontalAlignment(Horizontal::Right);child(area,value,2);
        updates.push_back([this,kind,line,value,chart]{
            auto metric=[kind](const Sample& a){return kind==Cpu?a.cpu:kind==Gpu?a.gpu:a.memory;};
            value.Text(number(metric(s),L"%"));
            media::PointCollection points;
            int i=60-int(history.size());
            for(auto& item:history){
                double v=metric(item);
                if(v>=0)points.Append({float(i*chart.ActualWidth()/59.),float(47.-v*.46)});
                ++i;
            }
            line.Points(points);
        });
        rows.Children().Append(card(area));
    }
    heading(L"Hardware");
    for(int id:{Network,CpuTemp,GpuTemp,Disk,Battery,Vram,Uptime}){
        live(metricIcons[id],names[id],[this,id]{
            auto g=reading(id,c,s);
            if(id==Disk&&s.drive==c.drive&&s.capacityBytes)
                return g.a.label+L" "+g.a.value+L"    "+g.b.label+L" "+g.b.value+L" free of "+diskSize(s.capacityBytes);
            return g.a.label+L" "+g.a.value+(g.b.value.empty()?L"":L"    "+g.b.label+L" "+g.b.value);
        });
    }
}
void Settings::colorSettings(){
    row(0xe790,L"Smart colors",toggle(c.smartColors),L"Highlight readings on the taskbar and in Quick View.");
    ui::StackPanel editor;editor.Spacing(12);editor.Margin({16,14,16,16});
    ui::ComboBox pick;pick.MinWidth(211);accessible(pick,L"Smart color metric");
    for(auto& rule:rules)pick.Items().Append(box_value(hstring(rule.title)));
    pick.SelectedIndex(int(selectedRule));
    pick.SelectionChanged([this](Inspect const& sender,auto&&){
        int i=sender.as<ui::ComboBox>().SelectedIndex();
        if(i>=0&&i<int(std::size(rules))){selectedRule=i;update();}
    });
    auto top=columns({-1,0});
    child(top,pick,0);
    auto reset=button(L"Reset limits",[this]{
        c.colorLimits[selectedRule]=rules[selectedRule].limits;save();
    });
    child(top,reset,1);editor.Children().Append(top);
    auto fields=columns({-1,-1,-1});fields.ColumnSpacing(10);
    std::array<ui::NumberBox,3> boxes;
    for(int i=0;i<3;++i){
        ui::StackPanel field;field.Spacing(6);
        auto title=horizontal(7);
        ui::Border dot;dot.Width(10);dot.Height(10);dot.CornerRadius({5,5,5,5});
        dot.Background(ink(levelColor(i+1,light(c,true))));
        const wchar_t* name=i==0?L"Yellow":i==1?L"Orange":L"Red";
        title.Children().Append(dot);title.Children().Append(label(name,13,500));
        field.Children().Append(title);
        auto box=boxes[i];box.MinWidth(0);
        box.SpinButtonPlacementMode(ui::NumberBoxSpinButtonPlacementMode::Inline);
        accessible(box,wstring(name)+L" threshold");
        box.ValueChanged([this,i](Inspect const& sender,auto&&){
            if(updatingLimits)return;
            auto v=sender.as<ui::NumberBox>().Value();
            if(!std::isfinite(v)){update();return;}
            c.colorLimits[selectedRule][i]=int(std::round(v));save();
        });
        field.Children().Append(box);child(fields,field,i);
    }
    editor.Children().Append(fields);
    auto hint=label(L"",12);hint.TextWrapping(x::TextWrapping::Wrap);hint.Opacity(.8);
    editor.Children().Append(hint);
    auto panel=card(editor);rows.Children().Append(panel);
    updates.push_back([this,panel,boxes,hint]{
        show(panel,c.smartColors);
        const auto& rule=rules[selectedRule];
        const auto& values=c.colorLimits[selectedRule];
        updatingLimits=true;
        for(int i=0;i<3;++i){
            auto box=boxes[i];
            int lower=rule.low?i+1:i-1,higher=rule.low?i-1:i+1;
            int lo=(lower<0||lower>2)?0:values[lower]+1;
            int hi=(higher<0||higher>2)?rule.maximum:values[higher]-1;
            if(box.Maximum()<lo)box.Maximum(hi);
            if(box.Minimum()!=lo)box.Minimum(lo);
            if(box.Maximum()!=hi)box.Maximum(hi);
            if(box.Value()!=values[i])box.Value(values[i]);
        }
        updatingLimits=false;
        hint.Text(rule.metric==Battery?L"At or below each level on battery power. Charging stays green.":
                  rule.low?L"Colors change when free space falls to or below each limit.":
                  L"Colors change when a reading reaches or exceeds each limit.");
    });
}
void Settings::rest(){
    switch(page){
        case Layout:{
            heading(L"Adaptive layout");
            note(L"TaskMeter follows the Windows taskbar. Select an edge above to preview and edit its layout. When space is limited, the first items in Metrics take priority.");
            row(0xe7f4,L"Show taskbar monitor",toggle(c.shown));
            row(0xe72e,L"Lock taskbar monitor",toggle(c.locked),L"Pass clicks to Windows. Use the tray icon to open TaskMeter.");
            auto displays=taskbars();
            ui::ComboBox display;
            for(auto& d:displays){
                display.Items().Append(box_value(d.title));
                if(d.id==c.display)display.SelectedIndex(display.Items().Size()-1);
            }
            if(display.SelectedIndex()<0)display.SelectedIndex(0);
            display.SelectionChanged([this,displays](Inspect const& item,auto&&){
                int i=item.as<ui::ComboBox>().SelectedIndex();
                if(i>=0&&i<int(displays.size())){c.display=displays[i].id;save();}
            });
            row(0xe7f4,L"Display",display,L"Falls back to the primary display if this taskbar disconnects.");
            auto shared=rows;
            ui::StackPanel wide,side;
            wide.Spacing(4);side.Spacing(4);
            shared.Children().Append(wide);shared.Children().Append(side);
            rows=wide;
            heading(L"Horizontal taskbar",L"Top and bottom");
            row(0xe8a1,L"Preferred position",choose(c.position,{L"Left",L"Right"}),L"TaskMeter uses an available gap on the taskbar.");
            row(0xe8fd,L"Single row",toggle(c.compact),L"Some readings may not fit in a narrow space.");
            row(0xe7c9,L"Horizontal offset (px)",num(c.offset,0,600));
            row(0xe74a,L"Vertical offset (px)",num(c.vertical,-8,8));
            row(0xe8ab,L"Spacing (px)",num(c.gap,4,36));
            row(0xe76f,L"Show dividers",toggle(c.dividers));
            rows=side;
            heading(L"Vertical taskbar",L"Left and right");
            row(0xe8a1,L"Preferred position",choose(c.sidePosition,{L"Top",L"Bottom"}),L"TaskMeter moves to a free gap when needed.");
            row(0xe74a,L"Offset from edge (px)",num(c.sideOffset,0,600));
            row(0xe8ab,L"Spacing (px)",num(c.sideGap,4,36));
            row(0xe76f,L"Show dividers",toggle(c.sideDividers));
            row(0xe8fd,L"Extra details",toggle(c.sideDetails),L"Show memory, free space and power details when space allows.");
            rows=shared;
            updates.push_back([this,wide,side]{show(wide,!sidePreview());show(side,sidePreview());});
            break;
        }
        case Typography:
            row(0xe8d2,L"Font family",choose(c.font,WStringList(std::begin(fonts),std::end(fonts))));
            row(0xe8e9,L"Horizontal text size (px)",num(c.size,9,18));
            row(0xe8e9,L"Vertical text size (px)",num(c.sideSize,9,18));
            row(0xe8dd,L"Font weight",choose(c.weight,{L"Regular",L"Semibold",L"Bold"}));
            note(L"Text scales with the display. The monitor limits the size to fit the taskbar.");break;
        case Appearance:{
            WStringList palette{L"Sky blue",L"Mint",L"Amber",L"Lavender",L"Rose",L"White",L"Graphite"};
            row(0xe790,L"Theme",choose(c.theme,{L"Follow Windows",L"Dark",L"Light"}));
            colorSettings();
            row(0xe91b,L"Transparent background",toggle(c.transparent));
            row(0xe793,L"Automatic text contrast",toggle(c.autoContrast));
            heading(L"Monitor colors");
            row(0xe74a,L"Upload",choose(c.upload,palette));
            row(0xe74b,L"Download",choose(c.download,palette));
            row(0xe8d2,L"Text",choose(c.text,palette),L"Applies when automatic contrast is off.");
            row(0xe790,L"Background",choose(c.background,palette),L"Applies when transparency is off.");break;
        }
        case Sensors:{
            heading(L"Processor");
            row(0xe950,L"Read CPU temperature",toggle(c.cpuSensor),L"Turning this off stops the sensor helper.");
            auto enable=button(L"Enable access",[this]{
                if(smoke||!c.cpuSensor||s.paused)return;
                sensorError=requestSensors(hwnd);
                requestedAt=GetTickCount64();
                if(auto host=FindWindowW(HostClass,nullptr))PostMessageW(host,Reload,0,0);
                update();
            });
            row(0xe72e,L"Hardware sensor access",enable,L"Windows asks for permission to run TaskMeter.Sensors.exe until you exit.");
            auto info=label(L"",13);info.TextWrapping(x::TextWrapping::Wrap);info.Margin({12,3,8,6});
            rows.Children().Append(info);
            updates.push_back([this,enable,info]{
                bool connected=s.thermal.tick!=0;
                bool pending=requestedAt&&!sensorError&&GetTickCount64()-requestedAt<13000;
                enable.IsEnabled(c.cpuSensor&&!connected&&!s.paused&&!pending);
                enable.Content(box_value(hstring(connected?L"Connected":pending?L"Connecting…":L"Enable access")));
                if(!c.cpuSensor)info.Text(L"CPU readings are turned off.");
                else if(s.paused)info.Text(L"Monitoring is paused. Resume from the tray to read temperatures.");
                else if(connected&&s.thermal.hasReading()){
                    requestedAt=0;sensorError=0;
                    info.Text(s.thermal.package>=0?L"Reading the Intel digital thermal sensors via PawnIO.":L"Reading the laptop’s built-in CPU sensor.");
                }else if(connected)info.Text(L"Sensor helper connected. Waiting for a valid CPU temperature.");
                else if(s.cpuTemp>=0)info.Text(L"Using the existing hardware monitor’s WMI readings.");
                else if(sensorError==ERROR_CANCELLED)info.Text(L"Permission was declined. You can try again at any time.");
                else if(sensorError)info.Text(L"Could not start the sensor helper. Windows error "+to_wstring(sensorError)+L".");
                else if(pending)info.Text(L"Waiting for the first sensor reading…");
                else if(requestedAt)info.Text(L"No reading received. Check the PawnIO installation or the Acer sensor provider.");
                else info.Text(L"Select Enable access to read CPU sensors without opening a separate monitoring app.");
            });
            live(0xe9ca,L"CPU temperature",[this]{return !c.cpuSensor||s.cpuTemp<0?wstring(L"N/A"):wstring(s.cpuSource)+L"   "+number(s.cpuTemp,L"°C");});
            ui::StackPanel cores;cores.Spacing(4);rows.Children().Append(cores);
            updates.push_back([this,cores,previous=-1,values=std::vector<ui::TextBlock>{}]()mutable{
                int count=c.cpuSensor&&s.thermal.hottest()>0?s.thermal.coreCount:0;
                if(count!=previous){
                    previous=count;cores.Children().Clear();values.clear();
                    for(int i=0;i<count;i+=5){
                        auto grid=columns({-1,-1,-1,-1,-1});grid.ColumnSpacing(4);
                        for(int j=0;j<5&&i+j<count;++j){
                            ui::StackPanel panel;panel.Padding({12,8,6,8});
                            auto title=label(L"Core "+to_wstring(i+j+1),12);title.Opacity(.75);
                            auto t=label(L"",16,600);
                            panel.Children().Append(title);panel.Children().Append(t);
                            child(grid,card(panel),j);values.push_back(t);
                        }
                        cores.Children().Append(grid);
                    }
                }
                for(int i=0;i<count;++i)values[i].Text(number(s.thermal.cores[i],L"°C"));
            });
            auto fan=label(L"",14,600);
            row(0xe9d9,L"Cooling fans",fan);
            auto fanCard=rows.Children().GetAt(rows.Children().Size()-1).as<Element>();
            updates.push_back([this,fan,fanCard]{
                show(fanCard,c.cpuSensor&&(s.thermal.cpuFan>=0||s.thermal.gpuFan>=0));
                fan.Text(L"CPU  "+number(s.thermal.cpuFan,L" RPM")+L"      GPU  "+number(s.thermal.gpuFan,L" RPM"));
            });
            row(0xe7e8,L"Ask for access when TaskMeter starts",toggle(c.askSensors),L"Show the Windows permission prompt at launch if CPU readings are on.");
            heading(L"GPU");
            row(0xe7f4,L"Read NVIDIA sensors",toggle(c.nvidia),L"Uses the NVIDIA driver. Polling may keep the dedicated GPU awake.");
            live(0xe7f8,L"Graphics adapter",[this]{return *s.gpuName?wstring(s.gpuName):wstring(L"N/A");});
            live(0xe9ca,L"GPU temperature",[this]{return number(s.gpuTemp,L"°C");});
            live(0xe964,L"Dedicated memory",[this]{return number(s.vramGB,L" GB",1)+L" / "+number(s.totalVram,L" GB",1);});
            note(L"N/A means there is no sensor reading. TaskMeter never estimates temperature from usage.");break;
        }
        case Notifications:{
            heading(L"Threshold alerts");
            auto alert=[&](const wchar_t* name,bool& enabled,int& val,int lo,int hi){
                auto panel=horizontal(15);auto box=num(val,lo,hi);auto on=toggle(enabled);
                accessible(on,name);accessible(box,wstring(name)+L" threshold");
                panel.Children().Append(box);panel.Children().Append(on);row(0xea8f,name,panel);
            };
            alert(L"CPU temperature ≥ °C",c.warnCpu,c.maxCpu,40,110);
            alert(L"GPU temperature ≥ °C",c.warnGpu,c.maxGpu,40,110);
            alert(L"Memory usage ≥ %",c.warnRam,c.maxRam,10,100);
            alert(L"Free disk space ≤ GB",c.warnDisk,c.minDisk,1,500);
            alert(L"Battery level ≤ %",c.warnBattery,c.minBattery,1,90);
            note(L"Windows notifications are limited to one per condition every five minutes. Missing readings never trigger alerts.");break;
        }
        case System:{
            heading(L"System tray");
            row(0xe8a7,L"Tray click action",choose(c.trayAction,{L"Quick View",L"Dashboard",L"Settings"}),
                L"Choose what opens on left-click. Right-click always opens the menu.");
            heading(L"Startup and monitoring");
            ui::ToggleSwitch on;on.IsOn(startup());
            on.Toggled([this](Inspect const& sourceArg,auto&&){auto t=sourceArg.as<ui::ToggleSwitch>();
                if(!smoke&&t.IsOn()!=startup()&&!setStartup(t.IsOn())){
                    t.IsOn(startup());MessageBoxW(hwnd,L"Could not change startup.",L"TaskMeter",MB_ICONWARNING);
                }
            });
            row(0xe7e8,L"Start with Windows",on,L"Launch the monitor in the background when you sign in.");
            row(0xe823,L"Refresh interval",choose(c.rate,{L"500 milliseconds",L"1 second",L"2 seconds",L"5 seconds",L"10 seconds"}));
            row(0xe777,L"Restore defaults",button(L"Reset",[this]{
                if(MessageBoxW(hwnd,L"Reset display, sensor and alert settings? Startup is unchanged.",L"TaskMeter",MB_YESNO|MB_DEFBUTTON2)==IDYES){
                    c=Config{};save();root.DispatcherQueue().TryEnqueue([this]{go(System);});
                }
            }));break;
        }
        case About:
            row(0xe9d9,L"TaskMeter",label(L"0.3.0  ·  x64"),L"Hardware monitoring for Windows 11");
            heading(L"Application");
            note(L"Built with C++20, Win32, DirectWrite and WinUI 3. Readings stay on this device.");
            row(0xe8b7,L"Local settings",button(L"Open folder",[]{
                auto dir=configPath().parent_path();std::error_code ec;fs::create_directories(dir,ec);
                ShellExecuteW(nullptr,L"open",dir.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
            }));
            note(L"JSON for Modern C++ © Niels Lohmann. See the third-party notices distributed with TaskMeter.");break;
    }
}
